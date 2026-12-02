/*
 * testes/rastreador_memoria.h - ferramenta auxiliar de análise de memória
 * ------------------------------------------------------------------------
 * NÃO faz parte do programa entregue (main.c continua sendo um arquivo único
 * e autossuficiente). Este cabeçalho é injetado apenas na compilação de teste:
 *
 *   gcc -Wall -Wextra -g -include testes/rastreador_memoria.h -o programa_rastreado main.c
 *
 * Ele substitui malloc/calloc/realloc/free por versões que registram cada
 * bloco (endereço, tamanho, arquivo:linha) e, ao encerrar o programa, imprime
 * em stderr o balanço: alocações, liberações, pico de memória, erros (free ou
 * realloc de ponteiro desconhecido / free duplo) e os blocos ainda pendentes.
 *
 * Serve como alternativa quando Valgrind ou AddressSanitizer não estão
 * disponíveis (ex.: GCC MinGW no Windows, que não traz libasan).
 */
#ifndef RASTREADOR_MEMORIA_H
#define RASTREADOR_MEMORIA_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RASTREADOR_MAX_BLOCOS 65536

typedef struct {
    void       *ptr;
    size_t      tamanho;
    const char *arquivo;
    int         linha;
} RastreadorBloco;

static RastreadorBloco rastreador_blocos[RASTREADOR_MAX_BLOCOS];
static size_t rastreador_vivos = 0;          /* blocos atualmente alocados      */
static size_t rastreador_alocacoes = 0;      /* chamadas a malloc/calloc         */
static size_t rastreador_reallocs = 0;       /* chamadas a realloc               */
static size_t rastreador_liberacoes = 0;     /* chamadas a free com ponteiro válido */
static size_t rastreador_bytes_vivos = 0;
static size_t rastreador_pico = 0;
static size_t rastreador_erros = 0;
static int    rastreador_registrado = 0;

static void rastreador_relatorio(void)
{
    size_t i;

    fprintf(stderr, "\n==== RASTREADOR DE MEMÓRIA (testes/rastreador_memoria.h) ====\n");
    fprintf(stderr, "alocações (malloc/calloc) : %lu\n", (unsigned long)rastreador_alocacoes);
    fprintf(stderr, "realloc                   : %lu\n", (unsigned long)rastreador_reallocs);
    fprintf(stderr, "liberações (free)         : %lu\n", (unsigned long)rastreador_liberacoes);
    fprintf(stderr, "pico de memória dinâmica  : %lu bytes\n", (unsigned long)rastreador_pico);
    fprintf(stderr, "erros de uso (free/realloc inválido): %lu\n", (unsigned long)rastreador_erros);
    if (rastreador_vivos == 0) {
        fprintf(stderr, "RESULTADO: nenhum vazamento - 0 bloco(s) pendente(s), 0 bytes.\n");
    } else {
        fprintf(stderr, "RESULTADO: %lu bloco(s) pendente(s), %lu bytes:\n",
                (unsigned long)rastreador_vivos, (unsigned long)rastreador_bytes_vivos);
        for (i = 0; i < rastreador_vivos; i++) {
            fprintf(stderr, "  %p  %lu bytes  alocado em %s:%d\n",
                    rastreador_blocos[i].ptr, (unsigned long)rastreador_blocos[i].tamanho,
                    rastreador_blocos[i].arquivo, rastreador_blocos[i].linha);
        }
    }
    fprintf(stderr, "==============================================================\n");
}

static void rastreador_iniciar(void)
{
    if (!rastreador_registrado) {
        atexit(rastreador_relatorio);       /* executa após o retorno de main */
        rastreador_registrado = 1;
    }
}

static long rastreador_indice(const void *ptr)
{
    size_t i;
    for (i = 0; i < rastreador_vivos; i++) {
        if (rastreador_blocos[i].ptr == ptr) {
            return (long)i;
        }
    }
    return -1;
}

static void rastreador_registrar(void *ptr, size_t tamanho, const char *arquivo, int linha)
{
    if (ptr == NULL) {
        return;
    }
    if (rastreador_vivos < RASTREADOR_MAX_BLOCOS) {
        rastreador_blocos[rastreador_vivos].ptr = ptr;
        rastreador_blocos[rastreador_vivos].tamanho = tamanho;
        rastreador_blocos[rastreador_vivos].arquivo = arquivo;
        rastreador_blocos[rastreador_vivos].linha = linha;
        rastreador_vivos++;
    } else {
        fprintf(stderr, "[rastreador] tabela cheia; bloco %p não rastreado\n", ptr);
        rastreador_erros++;
    }
    rastreador_bytes_vivos += tamanho;
    if (rastreador_bytes_vivos > rastreador_pico) {
        rastreador_pico = rastreador_bytes_vivos;
    }
}

static void rastreador_remover(long indice)
{
    rastreador_bytes_vivos -= rastreador_blocos[indice].tamanho;
    rastreador_blocos[indice] = rastreador_blocos[rastreador_vivos - 1];
    rastreador_vivos--;
}

static void *rastreador_malloc(size_t tamanho, const char *arquivo, int linha)
{
    void *ptr;
    rastreador_iniciar();
    ptr = malloc(tamanho);
    rastreador_alocacoes++;
    rastreador_registrar(ptr, tamanho, arquivo, linha);
    return ptr;
}

static void *rastreador_calloc(size_t quantidade, size_t tamanho, const char *arquivo, int linha)
{
    void *ptr;
    rastreador_iniciar();
    ptr = calloc(quantidade, tamanho);
    rastreador_alocacoes++;
    rastreador_registrar(ptr, quantidade * tamanho, arquivo, linha);
    return ptr;
}

static void *rastreador_realloc(void *ptr, size_t tamanho, const char *arquivo, int linha)
{
    void *novo;
    long indice = -1;

    rastreador_iniciar();
    if (ptr != NULL) {
        indice = rastreador_indice(ptr);
        if (indice < 0) {
            fprintf(stderr, "[rastreador] realloc de ponteiro desconhecido %p em %s:%d\n", ptr, arquivo, linha);
            rastreador_erros++;
        }
    }
    novo = realloc(ptr, tamanho);
    rastreador_reallocs++;
    if (novo == NULL) {
        return NULL;                        /* bloco original continua válido e registrado */
    }
    if (indice >= 0) {
        rastreador_remover(indice);
    }
    rastreador_registrar(novo, tamanho, arquivo, linha);
    return novo;
}

static void rastreador_free(void *ptr, const char *arquivo, int linha)
{
    long indice;

    rastreador_iniciar();
    if (ptr == NULL) {
        return;                             /* free(NULL) é permitido pelo padrão */
    }
    indice = rastreador_indice(ptr);
    if (indice < 0) {
        fprintf(stderr, "[rastreador] free de ponteiro desconhecido ou duplo %p em %s:%d\n", ptr, arquivo, linha);
        rastreador_erros++;
        return;
    }
    rastreador_remover(indice);
    rastreador_liberacoes++;
    free(ptr);
}

/* A partir daqui, todo uso em main.c passa pelas versões rastreadas. */
#define malloc(tamanho)            rastreador_malloc((tamanho), __FILE__, __LINE__)
#define calloc(quantidade, tamanho) rastreador_calloc((quantidade), (tamanho), __FILE__, __LINE__)
#define realloc(ptr, tamanho)      rastreador_realloc((ptr), (tamanho), __FILE__, __LINE__)
#define free(ptr)                  rastreador_free((ptr), __FILE__, __LINE__)

#endif /* RASTREADOR_MEMORIA_H */
