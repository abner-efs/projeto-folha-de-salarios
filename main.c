/*
 * =====================================================================
 *  1. CABEÇALHO DE IDENTIFICAÇÃO
 * =====================================================================
 *  Programa   : Folha de Salários - Gerenciador de Registros em C
 *  Projeto    : AV3 - Lógica de Programação II (Programação em Linguagem C)
 *  Equipe 4   : Abner Carvalho, Natan Fagundes, Lucas Silveira,
 *               Felipe Carrera, Wesley Rocha, Keven Barbosa, Maria Eduarda
 *  Curso      : Engenharia de Software - UNIJORGE, 4º semestre
 *  Data       : 14/11/2026
 *
 *  Descrição  : Sistema de cadastro de funcionários com menu textual que
 *               mantém os registros em um vetor alocado dinamicamente
 *               (ampliado com realloc), persiste os dados em arquivo
 *               binário (funcionarios.dat), consulta registros diretamente
 *               no arquivo com fseek/ftell, gera relatório em texto
 *               (relatorio_folha.txt) e aplica a regra de negócio do tema:
 *               cálculo do salário líquido a partir do salário-base, dos
 *               benefícios e dos descontos (INSS progressivo, IRRF e
 *               descontos informados).
 *
 *  Compilação : gcc -Wall -Wextra -o programa main.c
 *  Execução   : ./programa      (Linux)     |   .\programa.exe (Windows)
 * =====================================================================
 */

/*
 * =====================================================================
 *  2. BIBLIOTECAS E CONSTANTES
 * =====================================================================
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>   /* somente para ativar UTF-8 e cores no console do Windows */
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#endif

/* --- Limites dos campos textuais e da entrada --- */
#define TAM_NOME            60
#define TAM_CARGO           40
#define TAM_DEPTO           40
#define TAM_ENTRADA         256     /* buffer de leitura de linhas do teclado   */
#define TAM_OBS_MAXIMO      4096    /* sanidade ao ler observações do arquivo   */

/* --- Vetor dinâmico --- */
#define CAPACIDADE_INICIAL  4       /* propositalmente pequena para exercitar realloc */
#define FATOR_CRESCIMENTO   2

/* --- Arquivos --- */
#define ARQUIVO_DADOS       "funcionarios.dat"
#define ARQUIVO_TEMPORARIO  "funcionarios.tmp"
#define ARQUIVO_BACKUP      "funcionarios.bak"   /* cópia de um .dat que não pôde ser lido */
#define ARQUIVO_RELATORIO   "relatorio_folha.txt"

/* --- Faixas de validação --- */
#define MATRICULA_MIN       1
#define MATRICULA_MAX       999999
#define SALARIO_MIN         0.01f
#define VALOR_MAX           1000000.00f
#define DEPENDENTES_MAX     20

/* --- Parâmetros da regra de negócio (documentados no README.md) ---
 * Tabela progressiva do INSS (vigência 2024): cada faixa tributa apenas a
 * parcela do salário-base contida nela. Acima do teto da 4ª faixa não há
 * desconto adicional (teto de contribuição). */
#define INSS_TETO_FAIXA1    1412.00f
#define INSS_TETO_FAIXA2    2666.68f
#define INSS_TETO_FAIXA3    4000.03f
#define INSS_TETO_FAIXA4    7786.02f
#define INSS_ALIQ_FAIXA1    0.075f
#define INSS_ALIQ_FAIXA2    0.09f
#define INSS_ALIQ_FAIXA3    0.12f
#define INSS_ALIQ_FAIXA4    0.14f

/* Tabela do IRRF (vigência 2024): base = salário-base - INSS - dedução por
 * dependente. Aplica-se a alíquota da faixa e subtrai-se a parcela a deduzir. */
#define IRRF_DEDUCAO_DEPENDENTE 189.59f
#define IRRF_TETO_ISENTO    2259.20f
#define IRRF_TETO_FAIXA2    2826.65f
#define IRRF_TETO_FAIXA3    3751.05f
#define IRRF_TETO_FAIXA4    4664.68f
#define IRRF_ALIQ_FAIXA2    0.075f
#define IRRF_ALIQ_FAIXA3    0.15f
#define IRRF_ALIQ_FAIXA4    0.225f
#define IRRF_ALIQ_FAIXA5    0.275f
#define IRRF_DEDUZIR_FAIXA2 169.44f
#define IRRF_DEDUZIR_FAIXA3 381.44f
#define IRRF_DEDUZIR_FAIXA4 662.77f
#define IRRF_DEDUZIR_FAIXA5 896.00f

/* --- Cores ANSI para a interface textual (desafio opcional) --- */
#define COR_RESET   "\x1b[0m"
#define COR_TITULO  "\x1b[1;36m"
#define COR_OK      "\x1b[1;32m"
#define COR_AVISO   "\x1b[1;33m"
#define COR_ERRO    "\x1b[1;31m"
#define COR_DESTAQUE "\x1b[1m"

/* --- Opções do menu --- */
#define OPCAO_SAIR              0
#define OPCAO_CADASTRAR         1
#define OPCAO_LISTAR            2
#define OPCAO_BUSCAR_MATRICULA  3
#define OPCAO_BUSCAR_NOME       4
#define OPCAO_EDITAR            5
#define OPCAO_REMOVER           6
#define OPCAO_CALCULAR          7
#define OPCAO_ORDENAR           8
#define OPCAO_BUSCA_BINARIA     9
#define OPCAO_CONSULTA_ARQUIVO  10
#define OPCAO_RELATORIO         11
#define OPCAO_SALVAR            12
#define OPCAO_MAXIMA            12

/*
 * =====================================================================
 *  3. DEFINIÇÃO DOS TIPOS
 * =====================================================================
 */

/* Entidade principal do tema "Folha de salários". */
typedef struct {
    int    matricula;               /* chave única de identificação          */
    char   nome[TAM_NOME];
    char   cargo[TAM_CARGO];
    char   departamento[TAM_DEPTO];
    float  salario_base;
    float  beneficios;              /* vale-alimentação, plano de saúde etc. */
    float  descontos;               /* descontos informados (faltas, adiantamentos) */
    int    dependentes;             /* usado na dedução do IRRF              */
    char  *observacoes;             /* texto de tamanho variável (malloc)    */
} Funcionario;

/* Vetor dinâmico de funcionários: quantidade e capacidade são controladas
 * separadamente para permitir a ampliação com realloc. */
typedef struct {
    Funcionario *dados;
    int          quantidade;
    int          capacidade;
} Cadastro;

/* Resultado do cálculo da folha para um funcionário. */
typedef struct {
    float bruto;        /* salário-base + benefícios          */
    float inss;
    float base_irrf;
    float irrf;
    float liquido;      /* bruto - inss - irrf - descontos    */
} ResumoFolha;

/* Tipo de ponteiro para função de comparação usado na ordenação (qsort). */
typedef int (*FuncaoComparacao)(const void *, const void *);

/* Associa um critério de ordenação ao seu comparador. */
typedef struct {
    const char       *descricao;
    FuncaoComparacao  comparar;
} CriterioOrdenacao;

/*
 * =====================================================================
 *  4. PROTÓTIPOS DAS FUNÇÕES
 * =====================================================================
 */

/* 4.1 Interface e utilitários de texto */
void  configurar_console(void);
void  exibir_menu(void);
void  exibir_titulo(const char *texto);
void  exibir_ok(const char *mensagem);
void  exibir_aviso(const char *mensagem);
void  exibir_erro(const char *mensagem);
int   operacao_cancelada(void);
void  aparar_espacos(char *texto);
int   contem_ignorando_caso(const char *texto, const char *trecho);
char *duplicar_texto(const char *origem);
void  escrever_coluna(FILE *saida, const char *texto, int largura, int alinhar_direita);
void  exibir_cabecalho_lista(void);

/* 4.2 Entrada de dados robusta */
void  descartar_resto_da_linha(void);
int   ler_linha(char *destino, int tamanho);
char *ler_linha_dinamica(void);
int   ler_inteiro(const char *rotulo, int minimo, int maximo, int *destino, int permitir_vazio);
int   ler_real(const char *rotulo, float minimo, float maximo, float *destino, int permitir_vazio);
int   ler_texto(const char *rotulo, char *destino, int tamanho, int obrigatorio);
int   ler_confirmacao(const char *rotulo);

/* 4.3 Gerenciamento de memória */
int   inicializar_cadastro(Cadastro *cadastro);
int   garantir_capacidade(Cadastro *cadastro);
void  liberar_funcionario(Funcionario *funcionario);
void  liberar_cadastro(Cadastro *cadastro);

/* 4.4 Operações de cadastro (CRUD) */
int   ler_dados_funcionario(Funcionario *funcionario, int edicao);
int   cadastrar_funcionario(Cadastro *cadastro);
void  listar_funcionarios(const Cadastro *cadastro);
void  exibir_linha_funcionario(const Funcionario *funcionario);
void  exibir_funcionario(const Funcionario *funcionario);
Funcionario *buscar_por_matricula(const Cadastro *cadastro, int matricula);
int   buscar_por_nome(const Cadastro *cadastro, const char *trecho);
void  menu_buscar_matricula(const Cadastro *cadastro);
void  menu_buscar_nome(const Cadastro *cadastro);
int   editar_funcionario(Cadastro *cadastro);
int   remover_funcionario(Cadastro *cadastro);

/* 4.5 Regra de negócio: cálculo do salário líquido */
float calcular_inss(float salario_base);
float calcular_irrf(float base_calculo);
void  calcular_folha(const Funcionario *funcionario, ResumoFolha *resumo);
void  menu_calcular_salario(const Cadastro *cadastro);

/* 4.6 Ordenação e busca binária (desafios opcionais) */
int   comparar_por_nome(const void *a, const void *b);
int   comparar_por_salario(const void *a, const void *b);
int   comparar_por_matricula(const void *a, const void *b);
void  ordenar_cadastro(Cadastro *cadastro, FuncaoComparacao comparar);
void  menu_ordenar(Cadastro *cadastro);
Funcionario *busca_binaria_matricula(const Cadastro *cadastro, int matricula);
void  menu_busca_binaria(Cadastro *cadastro);

/* 4.7 Arquivos: persistência binária, consulta direta e relatório */
int   gravar_funcionario(FILE *arquivo, const Funcionario *funcionario);
int   ler_funcionario(FILE *arquivo, Funcionario *funcionario);
int   salvar_arquivo(const Cadastro *cadastro);
int   carregar_arquivo(Cadastro *cadastro);
void  preservar_arquivo_ilegivel(void);
void  consultar_no_arquivo(int matricula);
void  menu_consultar_arquivo(void);
int   gerar_relatorio(const Cadastro *cadastro);

/*
 * =====================================================================
 *  5. FUNÇÃO PRINCIPAL
 * =====================================================================
 */
int main(void)
{
    Cadastro cadastro;
    int opcao = OPCAO_SAIR;
    int executando = 1;

    configurar_console();

    if (!inicializar_cadastro(&cadastro)) {
        exibir_erro("Não foi possível reservar memória inicial. Encerrando.");
        return EXIT_FAILURE;
    }

    /* Primeira execução (arquivo inexistente) é tratada dentro da função. */
    if (!carregar_arquivo(&cadastro)) {
        exibir_aviso("Os dados do arquivo não puderam ser carregados por completo.");
    }

    while (executando) {
        exibir_menu();
        if (!ler_inteiro("Escolha uma opção: ", OPCAO_SAIR, OPCAO_MAXIMA, &opcao, 0)) {
            /* Entrada encerrada (EOF): encerra com segurança, salvando os dados. */
            printf("\nEntrada encerrada. Salvando e saindo...\n");
            opcao = OPCAO_SAIR;
        }

        switch (opcao) {
            case OPCAO_CADASTRAR:        cadastrar_funcionario(&cadastro);   break;
            case OPCAO_LISTAR:           listar_funcionarios(&cadastro);     break;
            case OPCAO_BUSCAR_MATRICULA: menu_buscar_matricula(&cadastro);   break;
            case OPCAO_BUSCAR_NOME:      menu_buscar_nome(&cadastro);        break;
            case OPCAO_EDITAR:           editar_funcionario(&cadastro);      break;
            case OPCAO_REMOVER:          remover_funcionario(&cadastro);     break;
            case OPCAO_CALCULAR:         menu_calcular_salario(&cadastro);   break;
            case OPCAO_ORDENAR:          menu_ordenar(&cadastro);            break;
            case OPCAO_BUSCA_BINARIA:    menu_busca_binaria(&cadastro);      break;
            case OPCAO_CONSULTA_ARQUIVO: menu_consultar_arquivo();           break;
            case OPCAO_RELATORIO:        gerar_relatorio(&cadastro);         break;
            case OPCAO_SALVAR:           salvar_arquivo(&cadastro);          break;
            case OPCAO_SAIR:
                executando = 0;
                break;
            default:
                exibir_aviso("Opção inexistente.");
                break;
        }
    }

    if (salvar_arquivo(&cadastro)) {
        exibir_ok("Dados gravados. Até logo!");
    } else {
        exibir_erro("Atenção: os dados NÃO foram gravados.");
    }

    /* Libera toda a memória dinâmica (vetor + campos observacoes). */
    liberar_cadastro(&cadastro);
    return EXIT_SUCCESS;
}

/*
 * =====================================================================
 *  6. IMPLEMENTAÇÃO DAS FUNÇÕES
 * =====================================================================
 */

/* ------------------------------------------------------------------ */
/* 6.1 Interface e utilitários de texto                                */
/* ------------------------------------------------------------------ */

/* Habilita UTF-8 e sequências ANSI de cor no console do Windows.
 * Em Linux/macOS não há nada a fazer. */
void configurar_console(void)
{
#ifdef _WIN32
    HANDLE saida = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD modo = 0;

    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
    if (saida != INVALID_HANDLE_VALUE && GetConsoleMode(saida, &modo)) {
        SetConsoleMode(saida, modo | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif
}

void exibir_menu(void)
{
    printf("\n" COR_TITULO "========== FOLHA DE SALÁRIOS - EQUIPE 4 ==========" COR_RESET "\n");
    printf("  1  - Cadastrar funcionário\n");
    printf("  2  - Listar funcionários\n");
    printf("  3  - Buscar por matrícula\n");
    printf("  4  - Buscar por nome (parcial)\n");
    printf("  5  - Editar funcionário\n");
    printf("  6  - Remover funcionário\n");
    printf("  7  - Calcular salário líquido (regra de negócio)\n");
    printf("  8  - Ordenar registros (nome / salário / matrícula)\n");
    printf("  9  - Busca binária por matrícula\n");
    printf("  10 - Consultar registro direto no arquivo (fseek/ftell)\n");
    printf("  11 - Gerar relatório em texto (%s)\n", ARQUIVO_RELATORIO);
    printf("  12 - Salvar agora (%s)\n", ARQUIVO_DADOS);
    printf("  0  - Salvar e sair\n");
    printf(COR_TITULO "===================================================" COR_RESET "\n");
}

void exibir_titulo(const char *texto)
{
    printf("\n" COR_TITULO "--- %s ---" COR_RESET "\n", texto != NULL ? texto : "");
}

void exibir_ok(const char *mensagem)
{
    printf(COR_OK "[OK] %s" COR_RESET "\n", mensagem != NULL ? mensagem : "");
}

void exibir_aviso(const char *mensagem)
{
    printf(COR_AVISO "[AVISO] %s" COR_RESET "\n", mensagem != NULL ? mensagem : "");
}

void exibir_erro(const char *mensagem)
{
    fprintf(stderr, COR_ERRO "[ERRO] %s" COR_RESET "\n", mensagem != NULL ? mensagem : "");
}

/* Usada quando a entrada termina (EOF) no meio de uma operação. */
int operacao_cancelada(void)
{
    exibir_aviso("Operação cancelada: a entrada de dados foi encerrada.");
    return 0;
}

/* Remove espaços em branco no início e no fim da string (in place). */
void aparar_espacos(char *texto)
{
    size_t inicio = 0;
    size_t fim;

    if (texto == NULL) {
        return;
    }
    fim = strlen(texto);
    while (fim > 0 && isspace((unsigned char)texto[fim - 1])) {
        texto[--fim] = '\0';
    }
    while (texto[inicio] != '\0' && isspace((unsigned char)texto[inicio])) {
        inicio++;
    }
    if (inicio > 0) {
        memmove(texto, texto + inicio, fim - inicio + 1);
    }
}

/* Verifica se 'trecho' ocorre em 'texto' sem diferenciar maiúsculas de
 * minúsculas (strcasestr não é padrão, por isso a implementação própria). */
int contem_ignorando_caso(const char *texto, const char *trecho)
{
    size_t tam_trecho;

    if (texto == NULL || trecho == NULL) {
        return 0;
    }
    tam_trecho = strlen(trecho);
    if (tam_trecho == 0) {
        return 1;
    }
    for (; *texto != '\0'; texto++) {           /* percorre com aritmética de ponteiros */
        size_t i = 0;
        while (i < tam_trecho && texto[i] != '\0' &&
               tolower((unsigned char)texto[i]) == tolower((unsigned char)trecho[i])) {
            i++;
        }
        if (i == tam_trecho) {
            return 1;
        }
    }
    return 0;
}

/* Cópia dinâmica de uma string (equivalente portátil de strdup). */
char *duplicar_texto(const char *origem)
{
    size_t tamanho;
    char *copia;

    if (origem == NULL) {
        origem = "";
    }
    tamanho = strlen(origem) + 1;
    copia = malloc(tamanho);
    if (copia == NULL) {
        return NULL;
    }
    memcpy(copia, origem, tamanho);
    return copia;
}

/* Escreve 'texto' ocupando exatamente 'largura' colunas visíveis. Caracteres
 * UTF-8 de vários bytes (acentos) contam como uma única coluna, o que o %-Ns
 * do printf não faz. Textos maiores são cortados no limite de um caractere;
 * menores são completados com espaços (à direita ou à esquerda). */
void escrever_coluna(FILE *saida, const char *texto, int largura, int alinhar_direita)
{
    int visiveis = 0;
    size_t bytes = 0;
    int i;

    if (saida == NULL) {
        return;
    }
    if (texto == NULL) {
        texto = "";
    }
    /* Avança caractere a caractere: um byte inicial seguido de 0 ou mais
     * bytes de continuação (padrão 10xxxxxx). */
    while (texto[bytes] != '\0' && visiveis < largura) {
        size_t proximo = bytes + 1;
        while (texto[proximo] != '\0' && ((unsigned char)texto[proximo] & 0xC0) == 0x80) {
            proximo++;
        }
        bytes = proximo;
        visiveis++;
    }
    if (alinhar_direita) {
        for (i = visiveis; i < largura; i++) {
            fputc(' ', saida);
        }
    }
    fwrite(texto, 1, bytes, saida);
    if (!alinhar_direita) {
        for (i = visiveis; i < largura; i++) {
            fputc(' ', saida);
        }
    }
}

/* Cabeçalho da tabela usada na listagem e na busca por nome. */
void exibir_cabecalho_lista(void)
{
    escrever_coluna(stdout, "Matr.", 8, 0);         putchar(' ');
    escrever_coluna(stdout, "Nome", 24, 0);         putchar(' ');
    escrever_coluna(stdout, "Cargo", 20, 0);        putchar(' ');
    escrever_coluna(stdout, "Departamento", 16, 0); putchar(' ');
    escrever_coluna(stdout, "Sal. base", 12, 1);    putchar(' ');
    escrever_coluna(stdout, "Líquido", 12, 1);      putchar('\n');
    printf("%-8s %-24s %-20s %-16s %12s %12s\n",
           "--------", "------------------------", "--------------------",
           "----------------", "------------", "------------");
}

/* ------------------------------------------------------------------ */
/* 6.2 Entrada de dados robusta                                        */
/* ------------------------------------------------------------------ */

void descartar_resto_da_linha(void)
{
    int caractere;
    while ((caractere = getchar()) != '\n' && caractere != EOF) {
        /* descarta */
    }
}

/* Lê uma linha em 'destino' (até tamanho-1 caracteres), remove o '\n' e
 * apara espaços. Se a linha for maior que o buffer, o excedente é descartado.
 * Retorna 1 em sucesso ou 0 quando a entrada terminou (EOF). */
int ler_linha(char *destino, int tamanho)
{
    size_t comprimento;

    if (destino == NULL || tamanho <= 0) {
        return 0;
    }
    if (fgets(destino, tamanho, stdin) == NULL) {
        destino[0] = '\0';
        return 0;
    }
    comprimento = strlen(destino);
    if (comprimento > 0 && destino[comprimento - 1] == '\n') {
        destino[comprimento - 1] = '\0';
    } else if (comprimento == (size_t)tamanho - 1) {
        descartar_resto_da_linha();
    }
    aparar_espacos(destino);
    return 1;
}

/* Lê uma linha de tamanho arbitrário, ampliando o buffer com realloc.
 * Retorna um ponteiro alocado dinamicamente (o chamador deve liberar) ou
 * NULL se a entrada terminou sem dados ou se faltou memória. */
char *ler_linha_dinamica(void)
{
    size_t capacidade = 16;
    size_t usado = 0;
    int caractere;
    char *buffer = malloc(capacidade);

    if (buffer == NULL) {
        return NULL;
    }
    while ((caractere = getchar()) != EOF && caractere != '\n') {
        if (usado + 1 >= capacidade) {
            /* Guarda o novo ponteiro em uma variável separada: se realloc
             * falhar, 'buffer' continua válido e pode ser liberado. */
            char *novo = realloc(buffer, capacidade * 2);
            if (novo == NULL) {
                free(buffer);
                return NULL;
            }
            buffer = novo;
            capacidade *= 2;
        }
        buffer[usado++] = (char)caractere;
    }
    if (caractere == EOF && usado == 0) {
        free(buffer);
        return NULL;
    }
    buffer[usado] = '\0';
    aparar_espacos(buffer);
    return buffer;
}

/* Lê um inteiro validado no intervalo [minimo, maximo]. Entradas como letras
 * são rejeitadas e o usuário pode tentar novamente. Com 'permitir_vazio',
 * uma linha em branco mantém o valor atual de *destino (usado na edição).
 * Retorna 1 em sucesso ou 0 se a entrada terminou (EOF). */
int ler_inteiro(const char *rotulo, int minimo, int maximo, int *destino, int permitir_vazio)
{
    char entrada[TAM_ENTRADA];
    char *fim;
    long valor;

    if (destino == NULL) {
        return 0;
    }
    for (;;) {
        printf("%s", rotulo != NULL ? rotulo : "");
        fflush(stdout);
        if (!ler_linha(entrada, sizeof entrada)) {
            return 0;
        }
        if (entrada[0] == '\0') {
            if (permitir_vazio) {
                return 1;
            }
            exibir_aviso("Digite um número inteiro.");
            continue;
        }
        valor = strtol(entrada, &fim, 10);
        if (fim == entrada || *fim != '\0') {
            exibir_aviso("Valor inválido: use apenas dígitos.");
            continue;
        }
        if (valor < minimo || valor > maximo) {
            printf(COR_AVISO "[AVISO] Informe um valor entre %d e %d." COR_RESET "\n", minimo, maximo);
            continue;
        }
        *destino = (int)valor;
        return 1;
    }
}

/* Lê um número real validado no intervalo [minimo, maximo]. Aceita vírgula
 * como separador decimal. Mesmas regras de 'permitir_vazio' de ler_inteiro. */
int ler_real(const char *rotulo, float minimo, float maximo, float *destino, int permitir_vazio)
{
    char entrada[TAM_ENTRADA];
    char *fim;
    char *virgula;
    float valor;

    if (destino == NULL) {
        return 0;
    }
    for (;;) {
        printf("%s", rotulo != NULL ? rotulo : "");
        fflush(stdout);
        if (!ler_linha(entrada, sizeof entrada)) {
            return 0;
        }
        if (entrada[0] == '\0') {
            if (permitir_vazio) {
                return 1;
            }
            exibir_aviso("Digite um valor numérico.");
            continue;
        }
        virgula = strchr(entrada, ',');
        if (virgula != NULL) {
            *virgula = '.';
        }
        valor = strtof(entrada, &fim);
        if (fim == entrada || *fim != '\0') {
            exibir_aviso("Valor inválido: use apenas números (ex.: 2500.50).");
            continue;
        }
        if (valor < minimo || valor > maximo) {
            printf(COR_AVISO "[AVISO] Informe um valor entre %.2f e %.2f." COR_RESET "\n", minimo, maximo);
            continue;
        }
        *destino = valor;
        return 1;
    }
}

/* Lê um texto para 'destino' (capacidade 'tamanho'). Se 'obrigatorio', não
 * aceita vazio; caso contrário, vazio mantém o conteúdo atual de 'destino'.
 * Textos maiores que o campo são rejeitados (não truncados em silêncio). */
int ler_texto(const char *rotulo, char *destino, int tamanho, int obrigatorio)
{
    char entrada[TAM_ENTRADA];

    if (destino == NULL || tamanho <= 0) {
        return 0;
    }
    for (;;) {
        printf("%s", rotulo != NULL ? rotulo : "");
        fflush(stdout);
        if (!ler_linha(entrada, sizeof entrada)) {
            return 0;
        }
        if (entrada[0] == '\0') {
            if (obrigatorio) {
                exibir_aviso("Este campo é obrigatório.");
                continue;
            }
            return 1;   /* mantém o valor atual */
        }
        if ((int)strlen(entrada) >= tamanho) {
            printf(COR_AVISO "[AVISO] Texto muito longo: máximo de %d caracteres." COR_RESET "\n", tamanho - 1);
            continue;
        }
        strcpy(destino, entrada);
        return 1;
    }
}

/* Pergunta S/N. Retorna 1 para sim, 0 para não ou entrada encerrada. */
int ler_confirmacao(const char *rotulo)
{
    char entrada[TAM_ENTRADA];

    for (;;) {
        printf("%s (S/N): ", rotulo != NULL ? rotulo : "Confirma?");
        fflush(stdout);
        if (!ler_linha(entrada, sizeof entrada)) {
            return 0;
        }
        if (entrada[0] != '\0' && entrada[1] == '\0') {
            if (toupper((unsigned char)entrada[0]) == 'S') {
                return 1;
            }
            if (toupper((unsigned char)entrada[0]) == 'N') {
                return 0;
            }
        }
        exibir_aviso("Responda S ou N.");
    }
}

/* ------------------------------------------------------------------ */
/* 6.3 Gerenciamento de memória                                        */
/* ------------------------------------------------------------------ */

int inicializar_cadastro(Cadastro *cadastro)
{
    if (cadastro == NULL) {
        return 0;
    }
    cadastro->quantidade = 0;
    cadastro->capacidade = 0;
    cadastro->dados = calloc(CAPACIDADE_INICIAL, sizeof(Funcionario));
    if (cadastro->dados == NULL) {
        return 0;
    }
    cadastro->capacidade = CAPACIDADE_INICIAL;
    return 1;
}

/* Garante espaço para mais um registro. Em caso de falha do realloc, o
 * ponteiro original e os dados existentes são preservados. */
int garantir_capacidade(Cadastro *cadastro)
{
    Funcionario *novo_vetor;
    int nova_capacidade;

    if (cadastro == NULL) {
        return 0;
    }
    if (cadastro->quantidade < cadastro->capacidade) {
        return 1;
    }
    nova_capacidade = cadastro->capacidade * FATOR_CRESCIMENTO;
    if (nova_capacidade <= cadastro->capacidade) {
        nova_capacidade = cadastro->capacidade + CAPACIDADE_INICIAL;
    }
    novo_vetor = realloc(cadastro->dados, (size_t)nova_capacidade * sizeof(Funcionario));
    if (novo_vetor == NULL) {
        exibir_erro("Falha ao ampliar o vetor de registros (memória insuficiente). Dados preservados.");
        return 0;
    }
    cadastro->dados = novo_vetor;
    cadastro->capacidade = nova_capacidade;
    printf(COR_DESTAQUE "[memória] capacidade ampliada para %d registros (realloc)." COR_RESET "\n",
           nova_capacidade);
    return 1;
}

/* Libera somente os campos dinâmicos de um registro. */
void liberar_funcionario(Funcionario *funcionario)
{
    if (funcionario == NULL) {
        return;
    }
    free(funcionario->observacoes);
    funcionario->observacoes = NULL;
}

/* Libera toda a memória dinâmica do cadastro (chamada ao encerrar). */
void liberar_cadastro(Cadastro *cadastro)
{
    int i;

    if (cadastro == NULL) {
        return;
    }
    if (cadastro->dados != NULL) {
        for (i = 0; i < cadastro->quantidade; i++) {
            liberar_funcionario(&cadastro->dados[i]);
        }
        free(cadastro->dados);
    }
    cadastro->dados = NULL;
    cadastro->quantidade = 0;
    cadastro->capacidade = 0;
}

/* ------------------------------------------------------------------ */
/* 6.4 Operações de cadastro (CRUD)                                    */
/* ------------------------------------------------------------------ */

/* Lê (ou edita) os campos de um funcionário, exceto a matrícula.
 * No modo edição, Enter mantém o valor atual exibido entre colchetes.
 * Retorna 1 em sucesso ou 0 se a entrada terminou. */
int ler_dados_funcionario(Funcionario *funcionario, int edicao)
{
    char rotulo[TAM_ENTRADA];
    float limite_descontos;
    char *observacoes;

    if (funcionario == NULL) {
        return 0;
    }
    if (edicao) {
        printf("(Pressione Enter para manter o valor atual mostrado entre colchetes)\n");
    }

    if (edicao) {
        snprintf(rotulo, sizeof rotulo, "Nome [%s]: ", funcionario->nome);
    } else {
        snprintf(rotulo, sizeof rotulo, "Nome: ");
    }
    if (!ler_texto(rotulo, funcionario->nome, TAM_NOME, !edicao)) {
        return 0;
    }

    if (edicao) {
        snprintf(rotulo, sizeof rotulo, "Cargo [%s]: ", funcionario->cargo);
    } else {
        snprintf(rotulo, sizeof rotulo, "Cargo: ");
    }
    if (!ler_texto(rotulo, funcionario->cargo, TAM_CARGO, !edicao)) {
        return 0;
    }

    if (edicao) {
        snprintf(rotulo, sizeof rotulo, "Departamento [%s]: ", funcionario->departamento);
    } else {
        snprintf(rotulo, sizeof rotulo, "Departamento: ");
    }
    if (!ler_texto(rotulo, funcionario->departamento, TAM_DEPTO, !edicao)) {
        return 0;
    }

    if (edicao) {
        snprintf(rotulo, sizeof rotulo, "Salário-base (R$) [%.2f]: ", funcionario->salario_base);
    } else {
        snprintf(rotulo, sizeof rotulo, "Salário-base (R$): ");
    }
    if (!ler_real(rotulo, SALARIO_MIN, VALOR_MAX, &funcionario->salario_base, edicao)) {
        return 0;
    }

    if (edicao) {
        snprintf(rotulo, sizeof rotulo, "Benefícios (R$) [%.2f]: ", funcionario->beneficios);
    } else {
        snprintf(rotulo, sizeof rotulo, "Benefícios (R$): ");
    }
    if (!ler_real(rotulo, 0.0f, VALOR_MAX, &funcionario->beneficios, edicao)) {
        return 0;
    }

    /* Os descontos informados não podem superar os proventos (base + benefícios). */
    limite_descontos = funcionario->salario_base + funcionario->beneficios;
    if (edicao) {
        snprintf(rotulo, sizeof rotulo, "Descontos (R$, máx. %.2f) [%.2f]: ",
                 limite_descontos, funcionario->descontos);
    } else {
        snprintf(rotulo, sizeof rotulo, "Descontos (R$, máx. %.2f): ", limite_descontos);
    }
    if (!ler_real(rotulo, 0.0f, limite_descontos, &funcionario->descontos,
                  edicao && funcionario->descontos <= limite_descontos)) {
        return 0;
    }

    if (edicao) {
        snprintf(rotulo, sizeof rotulo, "Dependentes [%d]: ", funcionario->dependentes);
    } else {
        snprintf(rotulo, sizeof rotulo, "Dependentes (0-%d): ", DEPENDENTES_MAX);
    }
    if (!ler_inteiro(rotulo, 0, DEPENDENTES_MAX, &funcionario->dependentes, edicao)) {
        return 0;
    }

    /* Campo textual de tamanho variável, alocado dinamicamente. */
    if (edicao) {
        printf("Observações [%s] (Enter mantém, '-' apaga): ",
               funcionario->observacoes != NULL ? funcionario->observacoes : "");
    } else {
        printf("Observações (opcional): ");
    }
    fflush(stdout);
    observacoes = ler_linha_dinamica();
    if (observacoes == NULL) {
        return 0;
    }
    /* CORREÇÃO 1: limita o texto ao máximo aceito na leitura do arquivo.
     * Sem isto, uma observação maior que TAM_OBS_MAXIMO era gravada, mas
     * rejeitada na carga seguinte, invalidando o registro inteiro. */
    if (strlen(observacoes) > (size_t)TAM_OBS_MAXIMO) {
        size_t corte = TAM_OBS_MAXIMO;
        while (corte > 0 && (observacoes[corte] & 0xC0) == 0x80) {
            corte--;                            /* não parte um caractere UTF-8 */
        }
        observacoes[corte] = '\0';
        printf(COR_AVISO "[AVISO] Observações limitadas a %d caracteres; o excedente foi descartado."
               COR_RESET "\n", TAM_OBS_MAXIMO);
    }
    if (edicao && observacoes[0] == '\0') {
        free(observacoes);                      /* mantém o texto atual */
    } else if (edicao && strcmp(observacoes, "-") == 0) {
        free(observacoes);
        free(funcionario->observacoes);
        funcionario->observacoes = duplicar_texto("");
        if (funcionario->observacoes == NULL) {
            return 0;
        }
    } else {
        free(funcionario->observacoes);         /* NULL no cadastro: free(NULL) é seguro */
        funcionario->observacoes = observacoes;
    }
    return 1;
}

int cadastrar_funcionario(Cadastro *cadastro)
{
    Funcionario novo;
    int matricula = 0;

    if (cadastro == NULL) {
        return 0;
    }
    exibir_titulo("CADASTRO DE FUNCIONÁRIO");
    memset(&novo, 0, sizeof novo);

    /* Chave única: repete até receber uma matrícula ainda não cadastrada. */
    for (;;) {
        if (!ler_inteiro("Matrícula: ", MATRICULA_MIN, MATRICULA_MAX, &matricula, 0)) {
            return operacao_cancelada();
        }
        if (buscar_por_matricula(cadastro, matricula) != NULL) {
            exibir_aviso("Matrícula já cadastrada. Informe outra.");
            continue;
        }
        break;
    }
    novo.matricula = matricula;

    if (!ler_dados_funcionario(&novo, 0)) {
        liberar_funcionario(&novo);
        return operacao_cancelada();
    }
    if (!garantir_capacidade(cadastro)) {
        liberar_funcionario(&novo);
        return 0;
    }
    cadastro->dados[cadastro->quantidade] = novo;   /* cópia da struct; a observação já é dinâmica */
    cadastro->quantidade++;

    exibir_ok("Funcionário cadastrado com sucesso.");
    exibir_funcionario(&cadastro->dados[cadastro->quantidade - 1]);
    return 1;
}

/* Lista todos os registros percorrendo o vetor com aritmética de ponteiros. */
void listar_funcionarios(const Cadastro *cadastro)
{
    const Funcionario *p;
    int i;

    if (cadastro == NULL || cadastro->dados == NULL) {
        return;
    }
    exibir_titulo("LISTA DE FUNCIONÁRIOS");
    if (cadastro->quantidade == 0) {
        exibir_aviso("Nenhum funcionário cadastrado.");
        return;
    }
    exibir_cabecalho_lista();
    p = cadastro->dados;
    for (i = 0; i < cadastro->quantidade; i++) {
        exibir_linha_funcionario(p + i);        /* equivalente a &p[i] / *(p + i) */
    }
    printf("\nTotal: %d registro(s) | capacidade atual do vetor: %d\n",
           cadastro->quantidade, cadastro->capacidade);
}

void exibir_linha_funcionario(const Funcionario *funcionario)
{
    ResumoFolha resumo;

    if (funcionario == NULL) {
        return;
    }
    calcular_folha(funcionario, &resumo);
    printf("%-8d ", funcionario->matricula);
    escrever_coluna(stdout, funcionario->nome, 24, 0);         putchar(' ');
    escrever_coluna(stdout, funcionario->cargo, 20, 0);        putchar(' ');
    escrever_coluna(stdout, funcionario->departamento, 16, 0);
    printf(" %12.2f %12.2f\n", funcionario->salario_base, resumo.liquido);
}

/* Ficha completa de um funcionário, com o detalhamento da folha. */
void exibir_funcionario(const Funcionario *funcionario)
{
    ResumoFolha resumo;

    if (funcionario == NULL) {
        exibir_aviso("Registro inválido.");
        return;
    }
    calcular_folha(funcionario, &resumo);
    printf("\n  Matrícula    : %d\n", funcionario->matricula);
    printf("  Nome         : %s\n", funcionario->nome);
    printf("  Cargo        : %s\n", funcionario->cargo);
    printf("  Departamento : %s\n", funcionario->departamento);
    printf("  Dependentes  : %d\n", funcionario->dependentes);
    printf("  Observações  : %s\n",
           (funcionario->observacoes != NULL && funcionario->observacoes[0] != '\0')
               ? funcionario->observacoes : "(nenhuma)");
    printf("  ------------------------------------------\n");
    printf("  Salário-base : R$ %12.2f\n", funcionario->salario_base);
    printf("  Benefícios   : R$ %12.2f (+)\n", funcionario->beneficios);
    printf("  Salário bruto: R$ %12.2f\n", resumo.bruto);
    printf("  INSS         : R$ %12.2f (-)\n", resumo.inss);
    printf("  IRRF         : R$ %12.2f (-)  base de cálculo R$ %.2f\n", resumo.irrf, resumo.base_irrf);
    printf("  Descontos    : R$ %12.2f (-)\n", funcionario->descontos);
    printf("  " COR_DESTAQUE "Salário líquido: R$ %10.2f" COR_RESET "\n", resumo.liquido);
    if (resumo.liquido < 0.0f) {
        exibir_aviso("Salário líquido negativo: revise os descontos deste funcionário.");
    }
}

/* Busca sequencial pela chave. Retorna ponteiro para o registro ou NULL.
 * O vetor é percorrido com aritmética de ponteiros (p++). */
Funcionario *buscar_por_matricula(const Cadastro *cadastro, int matricula)
{
    Funcionario *p;
    Funcionario *fim;

    if (cadastro == NULL || cadastro->dados == NULL) {
        return NULL;
    }
    fim = cadastro->dados + cadastro->quantidade;
    for (p = cadastro->dados; p < fim; p++) {
        if (p->matricula == matricula) {
            return p;
        }
    }
    return NULL;
}

/* Busca por correspondência parcial no nome. Retorna o número de registros
 * encontrados (e os exibe). */
int buscar_por_nome(const Cadastro *cadastro, const char *trecho)
{
    const Funcionario *p;
    int encontrados = 0;
    int i;

    if (cadastro == NULL || cadastro->dados == NULL || trecho == NULL) {
        return 0;
    }
    for (i = 0, p = cadastro->dados; i < cadastro->quantidade; i++, p++) {
        if (contem_ignorando_caso(p->nome, trecho)) {
            if (encontrados == 0) {
                exibir_cabecalho_lista();
            }
            exibir_linha_funcionario(p);
            encontrados++;
        }
    }
    return encontrados;
}

void menu_buscar_matricula(const Cadastro *cadastro)
{
    const Funcionario *encontrado;
    int matricula = 0;

    exibir_titulo("BUSCA POR MATRÍCULA");
    if (!ler_inteiro("Matrícula: ", MATRICULA_MIN, MATRICULA_MAX, &matricula, 0)) {
        operacao_cancelada();
        return;
    }
    encontrado = buscar_por_matricula(cadastro, matricula);
    if (encontrado == NULL) {
        exibir_aviso("Nenhum funcionário com essa matrícula.");
        return;
    }
    exibir_funcionario(encontrado);
}

void menu_buscar_nome(const Cadastro *cadastro)
{
    char trecho[TAM_NOME];
    int encontrados;

    exibir_titulo("BUSCA POR NOME (PARCIAL)");
    trecho[0] = '\0';
    if (!ler_texto("Digite parte do nome: ", trecho, sizeof trecho, 1)) {
        operacao_cancelada();
        return;
    }
    encontrados = buscar_por_nome(cadastro, trecho);
    if (encontrados == 0) {
        exibir_aviso("Nenhum nome contém o trecho informado.");
    } else {
        printf("\n%d registro(s) encontrado(s).\n", encontrados);
    }
}

/* Edita um registro existente. As alterações são feitas em uma cópia e só
 * são aplicadas se toda a leitura for concluída com sucesso. */
int editar_funcionario(Cadastro *cadastro)
{
    Funcionario *original;
    Funcionario copia;
    int matricula = 0;

    if (cadastro == NULL) {
        return 0;
    }
    exibir_titulo("EDIÇÃO DE FUNCIONÁRIO");
    if (!ler_inteiro("Matrícula do funcionário: ", MATRICULA_MIN, MATRICULA_MAX, &matricula, 0)) {
        return operacao_cancelada();
    }
    original = buscar_por_matricula(cadastro, matricula);
    if (original == NULL) {
        exibir_aviso("Matrícula não encontrada.");
        return 0;
    }
    exibir_funcionario(original);

    copia = *original;
    copia.observacoes = duplicar_texto(original->observacoes);
    if (copia.observacoes == NULL) {
        exibir_erro("Memória insuficiente para editar o registro.");
        return 0;
    }
    if (!ler_dados_funcionario(&copia, 1)) {
        liberar_funcionario(&copia);
        return operacao_cancelada();
    }
    liberar_funcionario(original);          /* libera a observação antiga */
    *original = copia;                      /* aplica os novos dados      */

    exibir_ok("Registro atualizado.");
    exibir_funcionario(original);
    return 1;
}

/* Remove um registro liberando seu campo dinâmico e compactando o vetor,
 * de modo que os registros válidos continuem em posições consecutivas. */
int remover_funcionario(Cadastro *cadastro)
{
    Funcionario *alvo;
    int matricula = 0;
    int indice;
    int restantes;

    if (cadastro == NULL) {
        return 0;
    }
    exibir_titulo("REMOÇÃO DE FUNCIONÁRIO");
    if (!ler_inteiro("Matrícula do funcionário: ", MATRICULA_MIN, MATRICULA_MAX, &matricula, 0)) {
        return operacao_cancelada();
    }
    alvo = buscar_por_matricula(cadastro, matricula);
    if (alvo == NULL) {
        exibir_aviso("Matrícula não encontrada.");
        return 0;
    }
    exibir_funcionario(alvo);
    if (!ler_confirmacao("Confirma a remoção?")) {
        exibir_aviso("Remoção cancelada.");
        return 0;
    }

    indice = (int)(alvo - cadastro->dados);     /* posição via diferença de ponteiros */
    restantes = cadastro->quantidade - indice - 1;

    liberar_funcionario(alvo);
    if (restantes > 0) {
        memmove(alvo, alvo + 1, (size_t)restantes * sizeof(Funcionario));
    }
    cadastro->quantidade--;
    /* Limpa a posição que ficou livre para não manter um ponteiro antigo. */
    memset(&cadastro->dados[cadastro->quantidade], 0, sizeof(Funcionario));

    exibir_ok("Funcionário removido e vetor compactado.");
    return 1;
}

/* ------------------------------------------------------------------ */
/* 6.5 Regra de negócio: cálculo do salário líquido                    */
/* ------------------------------------------------------------------ */

/* INSS progressivo: percorre as faixas e tributa apenas a parcela do salário
 * contida em cada uma. Exemplo para R$ 3.000,00:
 *   1412,00 * 7,5% + (2666,68 - 1412,00) * 9% + (3000,00 - 2666,68) * 12%. */
float calcular_inss(float salario_base)
{
    const float tetos[]     = { INSS_TETO_FAIXA1, INSS_TETO_FAIXA2, INSS_TETO_FAIXA3, INSS_TETO_FAIXA4 };
    const float aliquotas[] = { INSS_ALIQ_FAIXA1, INSS_ALIQ_FAIXA2, INSS_ALIQ_FAIXA3, INSS_ALIQ_FAIXA4 };
    const int total_faixas = (int)(sizeof tetos / sizeof tetos[0]);
    float base = salario_base;
    float piso = 0.0f;
    float inss = 0.0f;
    int faixa;

    if (base <= 0.0f) {
        return 0.0f;
    }
    if (base > INSS_TETO_FAIXA4) {
        base = INSS_TETO_FAIXA4;            /* teto de contribuição */
    }
    for (faixa = 0; faixa < total_faixas && base > piso; faixa++) {
        float limite = (base < tetos[faixa]) ? base : tetos[faixa];
        inss += (limite - piso) * aliquotas[faixa];
        piso = tetos[faixa];
    }
    return inss;
}

/* IRRF pela tabela mensal: alíquota da faixa sobre toda a base menos a
 * parcela a deduzir (equivalente ao cálculo progressivo). */
float calcular_irrf(float base_calculo)
{
    float imposto;

    if (base_calculo <= IRRF_TETO_ISENTO) {
        return 0.0f;
    }
    if (base_calculo <= IRRF_TETO_FAIXA2) {
        imposto = base_calculo * IRRF_ALIQ_FAIXA2 - IRRF_DEDUZIR_FAIXA2;
    } else if (base_calculo <= IRRF_TETO_FAIXA3) {
        imposto = base_calculo * IRRF_ALIQ_FAIXA3 - IRRF_DEDUZIR_FAIXA3;
    } else if (base_calculo <= IRRF_TETO_FAIXA4) {
        imposto = base_calculo * IRRF_ALIQ_FAIXA4 - IRRF_DEDUZIR_FAIXA4;
    } else {
        imposto = base_calculo * IRRF_ALIQ_FAIXA5 - IRRF_DEDUZIR_FAIXA5;
    }
    return imposto > 0.0f ? imposto : 0.0f;
}

/* Regra de negócio do tema:
 *   bruto   = salário-base + benefícios
 *   líquido = bruto - INSS(salário-base) - IRRF(base) - descontos informados
 * Os benefícios são somados integralmente e não compõem a base dos tributos
 * (simplificação adotada e documentada no README). */
void calcular_folha(const Funcionario *funcionario, ResumoFolha *resumo)
{
    if (funcionario == NULL || resumo == NULL) {
        return;
    }
    resumo->bruto     = funcionario->salario_base + funcionario->beneficios;
    resumo->inss      = calcular_inss(funcionario->salario_base);
    resumo->base_irrf = funcionario->salario_base - resumo->inss
                        - (float)funcionario->dependentes * IRRF_DEDUCAO_DEPENDENTE;
    if (resumo->base_irrf < 0.0f) {
        resumo->base_irrf = 0.0f;
    }
    resumo->irrf      = calcular_irrf(resumo->base_irrf);
    resumo->liquido   = resumo->bruto - resumo->inss - resumo->irrf - funcionario->descontos;
}

void menu_calcular_salario(const Cadastro *cadastro)
{
    const Funcionario *funcionario;
    int matricula = 0;

    exibir_titulo("CÁLCULO DO SALÁRIO LÍQUIDO");
    if (!ler_inteiro("Matrícula: ", MATRICULA_MIN, MATRICULA_MAX, &matricula, 0)) {
        operacao_cancelada();
        return;
    }
    funcionario = buscar_por_matricula(cadastro, matricula);
    if (funcionario == NULL) {
        exibir_aviso("Matrícula não encontrada.");
        return;
    }
    exibir_funcionario(funcionario);
}

/* ------------------------------------------------------------------ */
/* 6.6 Ordenação e busca binária (desafios opcionais)                  */
/* ------------------------------------------------------------------ */

int comparar_por_nome(const void *a, const void *b)
{
    const Funcionario *fa = (const Funcionario *)a;
    const Funcionario *fb = (const Funcionario *)b;
    return strcmp(fa->nome, fb->nome);
}

/* Ordem decrescente de salário-base. */
int comparar_por_salario(const void *a, const void *b)
{
    const Funcionario *fa = (const Funcionario *)a;
    const Funcionario *fb = (const Funcionario *)b;
    if (fa->salario_base < fb->salario_base) return 1;
    if (fa->salario_base > fb->salario_base) return -1;
    return 0;
}

int comparar_por_matricula(const void *a, const void *b)
{
    const Funcionario *fa = (const Funcionario *)a;
    const Funcionario *fb = (const Funcionario *)b;
    return (fa->matricula > fb->matricula) - (fa->matricula < fb->matricula);
}

/* Ordena o vetor com o critério recebido por ponteiro para função. */
void ordenar_cadastro(Cadastro *cadastro, FuncaoComparacao comparar)
{
    if (cadastro == NULL || cadastro->dados == NULL || comparar == NULL) {
        return;
    }
    if (cadastro->quantidade > 1) {
        qsort(cadastro->dados, (size_t)cadastro->quantidade, sizeof(Funcionario), comparar);
    }
}

void menu_ordenar(Cadastro *cadastro)
{
    /* Tabela de critérios: cada entrada guarda um ponteiro para função. */
    const CriterioOrdenacao criterios[] = {
        { "Nome (A-Z)",                   comparar_por_nome      },
        { "Salário-base (maior primeiro)", comparar_por_salario  },
        { "Matrícula (crescente)",        comparar_por_matricula },
    };
    const int total = (int)(sizeof criterios / sizeof criterios[0]);
    int escolha = 0;
    int i;

    exibir_titulo("ORDENAR REGISTROS");
    if (cadastro == NULL || cadastro->quantidade == 0) {
        exibir_aviso("Nenhum funcionário cadastrado.");
        return;
    }
    for (i = 0; i < total; i++) {
        printf("  %d - %s\n", i + 1, criterios[i].descricao);
    }
    if (!ler_inteiro("Critério: ", 1, total, &escolha, 0)) {
        operacao_cancelada();
        return;
    }
    ordenar_cadastro(cadastro, criterios[escolha - 1].comparar);
    printf(COR_OK "[OK] Registros ordenados por: %s" COR_RESET "\n", criterios[escolha - 1].descricao);
    listar_funcionarios(cadastro);
}

/* Busca binária: exige o vetor ordenado por matrícula. */
Funcionario *busca_binaria_matricula(const Cadastro *cadastro, int matricula)
{
    int inicio;
    int fim;

    if (cadastro == NULL || cadastro->dados == NULL) {
        return NULL;
    }
    inicio = 0;
    fim = cadastro->quantidade - 1;
    while (inicio <= fim) {
        int meio = inicio + (fim - inicio) / 2;
        Funcionario *candidato = cadastro->dados + meio;
        if (candidato->matricula == matricula) {
            return candidato;
        }
        if (candidato->matricula < matricula) {
            inicio = meio + 1;
        } else {
            fim = meio - 1;
        }
    }
    return NULL;
}

void menu_busca_binaria(Cadastro *cadastro)
{
    const Funcionario *encontrado;
    int matricula = 0;

    exibir_titulo("BUSCA BINÁRIA POR MATRÍCULA");
    if (cadastro == NULL || cadastro->quantidade == 0) {
        exibir_aviso("Nenhum funcionário cadastrado.");
        return;
    }
    if (!ler_inteiro("Matrícula: ", MATRICULA_MIN, MATRICULA_MAX, &matricula, 0)) {
        operacao_cancelada();
        return;
    }
    /* Garante a pré-condição da busca binária ordenando por matrícula. */
    ordenar_cadastro(cadastro, comparar_por_matricula);
    printf("(vetor ordenado por matrícula antes da busca)\n");
    encontrado = busca_binaria_matricula(cadastro, matricula);
    if (encontrado == NULL) {
        exibir_aviso("Matrícula não encontrada.");
        return;
    }
    exibir_funcionario(encontrado);
}

/* ------------------------------------------------------------------ */
/* 6.7 Arquivos: persistência binária, consulta direta e relatório     */
/* ------------------------------------------------------------------ */

/* Formato de cada registro no arquivo binário (campo a campo, nunca a
 * struct inteira, pois ela contém um ponteiro):
 *   int matricula | char nome[TAM_NOME] | char cargo[TAM_CARGO] |
 *   char departamento[TAM_DEPTO] | float salario_base | float beneficios |
 *   float descontos | int dependentes | int tam_obs | char obs[tam_obs]  */
int gravar_funcionario(FILE *arquivo, const Funcionario *funcionario)
{
    int tam_obs;

    if (arquivo == NULL || funcionario == NULL) {
        return 0;
    }
    tam_obs = (funcionario->observacoes != NULL) ? (int)strlen(funcionario->observacoes) : 0;

    if (fwrite(&funcionario->matricula, sizeof funcionario->matricula, 1, arquivo) != 1) return 0;
    if (fwrite(funcionario->nome, sizeof funcionario->nome, 1, arquivo) != 1) return 0;
    if (fwrite(funcionario->cargo, sizeof funcionario->cargo, 1, arquivo) != 1) return 0;
    if (fwrite(funcionario->departamento, sizeof funcionario->departamento, 1, arquivo) != 1) return 0;
    if (fwrite(&funcionario->salario_base, sizeof funcionario->salario_base, 1, arquivo) != 1) return 0;
    if (fwrite(&funcionario->beneficios, sizeof funcionario->beneficios, 1, arquivo) != 1) return 0;
    if (fwrite(&funcionario->descontos, sizeof funcionario->descontos, 1, arquivo) != 1) return 0;
    if (fwrite(&funcionario->dependentes, sizeof funcionario->dependentes, 1, arquivo) != 1) return 0;
    if (fwrite(&tam_obs, sizeof tam_obs, 1, arquivo) != 1) return 0;
    if (tam_obs > 0 && fwrite(funcionario->observacoes, 1, (size_t)tam_obs, arquivo) != (size_t)tam_obs) return 0;
    return 1;
}

/* Lê um registro no formato acima, alocando o campo observacoes e
 * garantindo a terminação da string. */
int ler_funcionario(FILE *arquivo, Funcionario *funcionario)
{
    int tam_obs = 0;

    if (arquivo == NULL || funcionario == NULL) {
        return 0;
    }
    memset(funcionario, 0, sizeof *funcionario);

    if (fread(&funcionario->matricula, sizeof funcionario->matricula, 1, arquivo) != 1) return 0;
    if (fread(funcionario->nome, sizeof funcionario->nome, 1, arquivo) != 1) return 0;
    if (fread(funcionario->cargo, sizeof funcionario->cargo, 1, arquivo) != 1) return 0;
    if (fread(funcionario->departamento, sizeof funcionario->departamento, 1, arquivo) != 1) return 0;
    if (fread(&funcionario->salario_base, sizeof funcionario->salario_base, 1, arquivo) != 1) return 0;
    if (fread(&funcionario->beneficios, sizeof funcionario->beneficios, 1, arquivo) != 1) return 0;
    if (fread(&funcionario->descontos, sizeof funcionario->descontos, 1, arquivo) != 1) return 0;
    if (fread(&funcionario->dependentes, sizeof funcionario->dependentes, 1, arquivo) != 1) return 0;
    if (fread(&tam_obs, sizeof tam_obs, 1, arquivo) != 1) return 0;

    /* Garante terminação dos textos fixos mesmo com arquivo adulterado. */
    funcionario->nome[TAM_NOME - 1] = '\0';
    funcionario->cargo[TAM_CARGO - 1] = '\0';
    funcionario->departamento[TAM_DEPTO - 1] = '\0';

    if (tam_obs < 0 || tam_obs > TAM_OBS_MAXIMO) {
        return 0;                               /* tamanho inconsistente */
    }
    funcionario->observacoes = malloc((size_t)tam_obs + 1);
    if (funcionario->observacoes == NULL) {
        return 0;
    }
    if (tam_obs > 0 && fread(funcionario->observacoes, 1, (size_t)tam_obs, arquivo) != (size_t)tam_obs) {
        free(funcionario->observacoes);
        funcionario->observacoes = NULL;
        return 0;
    }
    funcionario->observacoes[tam_obs] = '\0';
    return 1;
}

/* Grava: quantidade de registros e, em seguida, os registros. Escreve em um
 * arquivo temporário e só então substitui o definitivo, para que uma falha
 * no meio da gravação não corrompa os dados já salvos. */
int salvar_arquivo(const Cadastro *cadastro)
{
    FILE *arquivo;
    int i;

    if (cadastro == NULL || cadastro->dados == NULL) {
        return 0;
    }
    arquivo = fopen(ARQUIVO_TEMPORARIO, "wb");
    if (arquivo == NULL) {
        exibir_erro("Não foi possível abrir o arquivo de dados para gravação.");
        return 0;
    }
    if (fwrite(&cadastro->quantidade, sizeof cadastro->quantidade, 1, arquivo) != 1) {
        exibir_erro("Falha ao gravar o cabeçalho do arquivo.");
        fclose(arquivo);
        remove(ARQUIVO_TEMPORARIO);
        return 0;
    }
    for (i = 0; i < cadastro->quantidade; i++) {
        if (!gravar_funcionario(arquivo, &cadastro->dados[i])) {
            exibir_erro("Falha ao gravar um registro no arquivo.");
            fclose(arquivo);
            remove(ARQUIVO_TEMPORARIO);
            return 0;
        }
    }
    if (fclose(arquivo) != 0) {
        exibir_erro("Falha ao fechar o arquivo de dados.");
        remove(ARQUIVO_TEMPORARIO);
        return 0;
    }
    remove(ARQUIVO_DADOS);                      /* pode não existir na 1ª execução */
    if (rename(ARQUIVO_TEMPORARIO, ARQUIVO_DADOS) != 0) {
        exibir_erro("Falha ao substituir o arquivo de dados.");
        return 0;
    }
    printf(COR_OK "[OK] %d registro(s) gravado(s) em %s." COR_RESET "\n",
           cadastro->quantidade, ARQUIVO_DADOS);
    return 1;
}

/* Carrega os registros na inicialização. Se o arquivo não existir
 * (primeira execução), inicia com o cadastro vazio. */
int carregar_arquivo(Cadastro *cadastro)
{
    FILE *arquivo;
    int quantidade = 0;
    int i;

    if (cadastro == NULL) {
        return 0;
    }
    arquivo = fopen(ARQUIVO_DADOS, "rb");
    if (arquivo == NULL) {
        printf("Arquivo %s não encontrado: primeira execução, iniciando cadastro vazio.\n",
               ARQUIVO_DADOS);
        return 1;
    }
    if (fread(&quantidade, sizeof quantidade, 1, arquivo) != 1 || quantidade < 0) {
        exibir_erro("Arquivo de dados vazio ou corrompido; iniciando sem registros.");
        fclose(arquivo);
        preservar_arquivo_ilegivel();           /* CORREÇÃO 2 */
        return 0;
    }
    for (i = 0; i < quantidade; i++) {
        if (!garantir_capacidade(cadastro)) {
            fclose(arquivo);
            return 0;
        }
        if (!ler_funcionario(arquivo, &cadastro->dados[cadastro->quantidade])) {
            printf(COR_ERRO "[ERRO] Registro %d ilegível; %d registro(s) carregado(s)." COR_RESET "\n",
                   i + 1, cadastro->quantidade);
            fclose(arquivo);
            preservar_arquivo_ilegivel();       /* CORREÇÃO 2 */
            return 0;
        }
        cadastro->quantidade++;
    }
    fclose(arquivo);
    printf("%d registro(s) carregado(s) de %s.\n", cadastro->quantidade, ARQUIVO_DADOS);
    return 1;
}

/* CORREÇÃO 2: quando o arquivo de dados não pôde ser lido por completo, o
 * programa seguia com os registros parciais e, ao sair, gravava por cima do
 * original, perdendo para sempre os registros que não conseguiu ler. Agora o
 * arquivo problemático é renomeado para funcionarios.bak antes disso. */
void preservar_arquivo_ilegivel(void)
{
    remove(ARQUIVO_BACKUP);                     /* descarta uma cópia antiga, se houver */
    if (rename(ARQUIVO_DADOS, ARQUIVO_BACKUP) == 0) {
        printf(COR_AVISO "[AVISO] O arquivo original foi preservado como %s; "
               "um novo %s será criado ao salvar." COR_RESET "\n", ARQUIVO_BACKUP, ARQUIVO_DADOS);
    } else {
        exibir_erro("Não foi possível preservar uma cópia do arquivo de dados ilegível.");
    }
}

/* Consulta um registro diretamente no arquivo, sem carregar todos na memória.
 * Como as observações têm tamanho variável, os registros não têm tamanho
 * fixo: o programa lê apenas a matrícula e o tamanho da observação de cada
 * registro e usa fseek para saltar o restante, até achar a matrícula. */
void consultar_no_arquivo(int matricula)
{
    FILE *arquivo;
    Funcionario funcionario;
    int quantidade = 0;
    int encontrado = 0;
    int i;
    /* bytes entre a matrícula e o campo tam_obs (parte fixa restante) */
    const long salto_parte_fixa = (long)(TAM_NOME + TAM_CARGO + TAM_DEPTO
                                         + 3 * sizeof(float) + sizeof(int));

    arquivo = fopen(ARQUIVO_DADOS, "rb");
    if (arquivo == NULL) {
        exibir_aviso("O arquivo de dados ainda não existe. Use a opção Salvar antes.");
        return;
    }
    if (fread(&quantidade, sizeof quantidade, 1, arquivo) != 1) {
        exibir_erro("Não foi possível ler o cabeçalho do arquivo.");
        fclose(arquivo);
        return;
    }
    for (i = 0; i < quantidade && !encontrado; i++) {
        long inicio_registro = ftell(arquivo);
        int matricula_lida = 0;
        int tam_obs = 0;

        if (inicio_registro < 0 ||
            fread(&matricula_lida, sizeof matricula_lida, 1, arquivo) != 1) {
            exibir_erro("Falha de leitura ao percorrer o arquivo.");
            break;
        }
        if (matricula_lida == matricula) {
            /* Volta ao início do registro e o lê por completo. */
            if (fseek(arquivo, inicio_registro, SEEK_SET) != 0 ||
                !ler_funcionario(arquivo, &funcionario)) {
                exibir_erro("Falha ao ler o registro encontrado.");
                break;
            }
            printf("Registro localizado no arquivo: posição %d de %d, deslocamento %ld bytes "
                   "(ftell), %ld bytes até o fim do registro.\n",
                   i + 1, quantidade, inicio_registro, ftell(arquivo) - inicio_registro);
            printf("(dados conforme o último salvamento em %s)\n", ARQUIVO_DADOS);
            exibir_funcionario(&funcionario);
            liberar_funcionario(&funcionario);
            encontrado = 1;
            break;
        }
        /* Não é o procurado: salta a parte fixa e, depois, a observação. */
        if (fseek(arquivo, salto_parte_fixa, SEEK_CUR) != 0 ||
            fread(&tam_obs, sizeof tam_obs, 1, arquivo) != 1 ||
            tam_obs < 0 || fseek(arquivo, (long)tam_obs, SEEK_CUR) != 0) {
            exibir_erro("Falha ao saltar um registro no arquivo.");
            break;
        }
    }
    if (!encontrado) {
        exibir_aviso("Matrícula não encontrada no arquivo.");
    }
    fclose(arquivo);
}

void menu_consultar_arquivo(void)
{
    int matricula = 0;

    exibir_titulo("CONSULTA DIRETA NO ARQUIVO (fseek/ftell)");
    if (!ler_inteiro("Matrícula: ", MATRICULA_MIN, MATRICULA_MAX, &matricula, 0)) {
        operacao_cancelada();
        return;
    }
    consultar_no_arquivo(matricula);
}

/* Gera o relatório da folha em arquivo texto: listagem formatada, totais
 * gerais, médias, maior/menor líquido e totais por departamento. */
int gerar_relatorio(const Cadastro *cadastro)
{
    FILE *relatorio;
    const Funcionario *p;
    const Funcionario *fim;
    ResumoFolha resumo;
    float total_base = 0.0f, total_beneficios = 0.0f, total_inss = 0.0f;
    float total_irrf = 0.0f, total_descontos = 0.0f, total_liquido = 0.0f;
    const Funcionario *maior = NULL;
    const Funcionario *menor = NULL;
    float maior_liquido = 0.0f, menor_liquido = 0.0f;
    time_t agora;
    char data[32];
    int i;

    if (cadastro == NULL || cadastro->dados == NULL) {
        return 0;
    }
    exibir_titulo("GERAÇÃO DO RELATÓRIO");
    relatorio = fopen(ARQUIVO_RELATORIO, "w");
    if (relatorio == NULL) {
        exibir_erro("Não foi possível criar o arquivo de relatório.");
        return 0;
    }

    agora = time(NULL);
    if (strftime(data, sizeof data, "%d/%m/%Y %H:%M", localtime(&agora)) == 0) {
        strcpy(data, "data indisponível");
    }

    fprintf(relatorio, "================================================================================================================================\n");
    fprintf(relatorio, "                                            RELATÓRIO DA FOLHA DE SALÁRIOS - EQUIPE 4\n");
    fprintf(relatorio, "                                            Gerado em %s | %d funcionário(s)\n", data, cadastro->quantidade);
    fprintf(relatorio, "================================================================================================================================\n");
    fprintf(relatorio, "%-7s %-22s %-18s %-14s %10s %10s %9s %9s %9s ",
            "Matr.", "Nome", "Cargo", "Departamento", "Sal.base", "Benef.", "INSS", "IRRF", "Desc.");
    escrever_coluna(relatorio, "Líquido", 11, 1);
    fprintf(relatorio, "\n--------------------------------------------------------------------------------------------------------------------------------\n");

    fim = cadastro->dados + cadastro->quantidade;
    for (p = cadastro->dados; p < fim; p++) {               /* aritmética de ponteiros */
        calcular_folha(p, &resumo);
        fprintf(relatorio, "%-7d ", p->matricula);
        escrever_coluna(relatorio, p->nome, 22, 0);         fputc(' ', relatorio);
        escrever_coluna(relatorio, p->cargo, 18, 0);        fputc(' ', relatorio);
        escrever_coluna(relatorio, p->departamento, 14, 0);
        if (fprintf(relatorio, " %10.2f %10.2f %9.2f %9.2f %9.2f %11.2f\n",
                    p->salario_base, p->beneficios, resumo.inss, resumo.irrf,
                    p->descontos, resumo.liquido) < 0) {
            exibir_erro("Falha ao escrever no relatório.");
            fclose(relatorio);
            return 0;
        }
        if (p->observacoes != NULL && p->observacoes[0] != '\0') {
            fprintf(relatorio, "        Obs.: %s\n", p->observacoes);
        }
        total_base       += p->salario_base;
        total_beneficios += p->beneficios;
        total_inss       += resumo.inss;
        total_irrf       += resumo.irrf;
        total_descontos  += p->descontos;
        total_liquido    += resumo.liquido;
        if (maior == NULL || resumo.liquido > maior_liquido) {
            maior = p;
            maior_liquido = resumo.liquido;
        }
        if (menor == NULL || resumo.liquido < menor_liquido) {
            menor = p;
            menor_liquido = resumo.liquido;
        }
    }

    fprintf(relatorio, "--------------------------------------------------------------------------------------------------------------------------------\n");
    fprintf(relatorio, "%-64s %10.2f %10.2f %9.2f %9.2f %9.2f %11.2f\n", "TOTAIS",
            total_base, total_beneficios, total_inss, total_irrf, total_descontos, total_liquido);
    fprintf(relatorio, "\nRESUMO GERAL\n");
    fprintf(relatorio, "  Funcionários            : %d\n", cadastro->quantidade);
    fprintf(relatorio, "  Total bruto (base+benef): R$ %.2f\n", total_base + total_beneficios);
    fprintf(relatorio, "  Total de encargos (INSS+IRRF): R$ %.2f\n", total_inss + total_irrf);
    fprintf(relatorio, "  Total de descontos      : R$ %.2f\n", total_descontos);
    fprintf(relatorio, "  Total líquido a pagar   : R$ %.2f\n", total_liquido);
    if (cadastro->quantidade > 0) {
        fprintf(relatorio, "  Salário líquido médio   : R$ %.2f\n", total_liquido / (float)cadastro->quantidade);
    }
    if (maior != NULL && menor != NULL) {
        fprintf(relatorio, "  Maior líquido           : %s (R$ %.2f)\n", maior->nome, maior_liquido);
        fprintf(relatorio, "  Menor líquido           : %s (R$ %.2f)\n", menor->nome, menor_liquido);
    }

    /* Totais por departamento: cada departamento é somado na primeira vez em
     * que aparece; ocorrências seguintes do mesmo nome são ignoradas. */
    fprintf(relatorio, "\nTOTAIS POR DEPARTAMENTO\n");
    fprintf(relatorio, "  %-20s %6s %14s %14s\n", "Departamento", "Qtd.", "Sal. base", "Líquido");
    for (i = 0; i < cadastro->quantidade; i++) {
        const char *depto = cadastro->dados[i].departamento;
        float soma_base = 0.0f, soma_liquido = 0.0f;
        int quantidade = 0;
        int j;
        int repetido = 0;

        for (j = 0; j < i; j++) {
            if (strcmp(cadastro->dados[j].departamento, depto) == 0) {
                repetido = 1;
                break;
            }
        }
        if (repetido) {
            continue;
        }
        for (j = i; j < cadastro->quantidade; j++) {
            if (strcmp(cadastro->dados[j].departamento, depto) == 0) {
                calcular_folha(&cadastro->dados[j], &resumo);
                soma_base += cadastro->dados[j].salario_base;
                soma_liquido += resumo.liquido;
                quantidade++;
            }
        }
        fprintf(relatorio, "  %-20.20s %6d %14.2f %14.2f\n", depto, quantidade, soma_base, soma_liquido);
    }

    fprintf(relatorio, "\nParâmetros: INSS progressivo (7,5%% / 9%% / 12%% / 14%%, teto R$ %.2f); "
                       "IRRF tabela mensal (isento até R$ %.2f, dedução por dependente R$ %.2f).\n",
            (double)INSS_TETO_FAIXA4, (double)IRRF_TETO_ISENTO, (double)IRRF_DEDUCAO_DEPENDENTE);

    if (ferror(relatorio)) {
        exibir_erro("Ocorreu um erro de escrita no relatório.");
        fclose(relatorio);
        return 0;
    }
    if (fclose(relatorio) != 0) {
        exibir_erro("Falha ao fechar o arquivo de relatório.");
        return 0;
    }
    printf(COR_OK "[OK] Relatório gerado em %s (%d funcionário(s), líquido total R$ %.2f)." COR_RESET "\n",
           ARQUIVO_RELATORIO, cadastro->quantidade, total_liquido);
    return 1;
}
