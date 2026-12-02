# Folha de Salários – Gerenciador de Registros em C

**Projeto AV3 – Lógica de Programação II (Programação em Linguagem C)**
**Equipe 4:** Abner Carvalho · Natan Fagundes · Lucas Silveira · Felipe Carrera · Wesley Rocha · Keven Barbosa · Maria Eduarda
**Tema:** Folha de salários (entidade principal: `Funcionario`)
**Curso:** Engenharia de Software – UNIJORGE, 4º semestre

## 1. Descrição

Sistema de cadastro de funcionários com interface textual e menu interativo. Os registros ficam em um
**vetor alocado dinamicamente** (capacidade inicial 4, ampliado com `realloc`), são **persistidos em
arquivo binário** (`funcionarios.dat`) e recuperados automaticamente na próxima execução. O programa
também consulta um registro **diretamente no arquivo com `fseek`/`ftell`**, gera um **relatório em
texto** (`relatorio_folha.txt`) e aplica a regra de negócio do tema: **cálculo do salário líquido** a
partir do salário-base, dos benefícios e dos descontos.

Todo o código está em um único arquivo, [`main.c`](main.c), organizado nas seções exigidas pelo edital:
cabeçalho, bibliotecas/constantes, tipos, protótipos, `main` e implementação das funções agrupadas por
responsabilidade.

## 2. Funcionalidades (menu)

| Opção | Função | Requisito atendido |
|------:|--------|--------------------|
| 1 | Cadastrar funcionário | Validação, chave única, textos obrigatórios, sem valores negativos |
| 2 | Listar funcionários | Listagem formatada com salário líquido calculado |
| 3 | Buscar por matrícula | Busca que retorna ponteiro ou `NULL` |
| 4 | Buscar por nome (parcial) | Correspondência parcial, sem diferenciar maiúsculas |
| 5 | Editar funcionário | Mantém as regras de validação; Enter preserva o valor atual |
| 6 | Remover funcionário | Libera o campo dinâmico e compacta o vetor |
| 7 | Calcular salário líquido | Regra de negócio do tema |
| 8 | Ordenar registros | Ponteiros para função (`qsort`) – desafio opcional |
| 9 | Busca binária por matrícula | Vetor ordenado previamente – desafio opcional |
| 10 | Consultar registro direto no arquivo | `fseek`/`ftell`, sem carregar tudo em memória |
| 11 | Gerar relatório em texto | `fprintf` com listagem e totais |
| 12 | Salvar agora | `fwrite` (quantidade + registros) |
| 0 | Salvar e sair | Grava os dados e libera toda a memória |

## 3. Modelagem

```c
typedef struct {
    int    matricula;             /* chave única                               */
    char   nome[60];
    char   cargo[40];
    char   departamento[40];
    float  salario_base;
    float  beneficios;
    float  descontos;             /* descontos informados (faltas, adiantamentos) */
    int    dependentes;           /* dedução no IRRF                           */
    char  *observacoes;           /* texto de tamanho variável, alocado com malloc */
} Funcionario;

typedef struct {
    Funcionario *dados;           /* vetor dinâmico                            */
    int quantidade;               /* registros cadastrados                     */
    int capacidade;               /* posições disponíveis                      */
} Cadastro;
```

Nove campos, com `int`, `float`, `char[]` e um `char *` dinâmico, atendendo ao mínimo de seis campos de
tipos variados.

### Validações aplicadas

- Matrícula entre 1 e 999999 e **única** (duplicada é rejeitada).
- Nome, cargo e departamento **obrigatórios** e limitados ao tamanho do campo (texto longo é rejeitado, não truncado).
- Salário-base maior que zero; benefícios e descontos não negativos.
- Descontos informados não podem superar os proventos (salário-base + benefícios).
- Dependentes entre 0 e 20.
- Letras em campos numéricos são rejeitadas e o programa pede o valor novamente (`fgets` + `strtol`/`strtof`). Vírgula decimal é aceita.
- Se a entrada terminar (EOF/Ctrl+D) no meio de uma operação, ela é cancelada e o programa salva e encerra sem vazamentos.

## 4. Regra de negócio: salário líquido

```
bruto      = salário-base + benefícios
INSS       = tabela progressiva sobre o salário-base
base IRRF  = salário-base − INSS − (dependentes × 189,59)
IRRF       = tabela mensal sobre a base IRRF
líquido    = bruto − INSS − IRRF − descontos informados
```

Simplificação adotada: os benefícios são somados integralmente ao líquido e não compõem a base dos
tributos. Os parâmetros ficam em `#define` no início de `main.c`.

**INSS (progressivo, tabela 2024)** – cada faixa tributa apenas a parcela do salário contida nela; acima
do teto não há desconto adicional.

| Faixa do salário-base | Alíquota |
|-----------------------|---------:|
| até R$ 1.412,00 | 7,5 % |
| de R$ 1.412,01 a R$ 2.666,68 | 9 % |
| de R$ 2.666,69 a R$ 4.000,03 | 12 % |
| de R$ 4.000,04 a R$ 7.786,02 | 14 % |

**IRRF (tabela mensal 2024)** – alíquota sobre a base menos a parcela a deduzir; dedução de R$ 189,59 por dependente.

| Base de cálculo | Alíquota | Parcela a deduzir |
|-----------------|---------:|------------------:|
| até R$ 2.259,20 | isento | – |
| de R$ 2.259,21 a R$ 2.826,65 | 7,5 % | R$ 169,44 |
| de R$ 2.826,66 a R$ 3.751,05 | 15 % | R$ 381,44 |
| de R$ 3.751,06 a R$ 4.664,68 | 22,5 % | R$ 662,77 |
| acima de R$ 4.664,68 | 27,5 % | R$ 896,00 |

**Exemplo** – salário-base R$ 3.000,00, benefícios R$ 500,00, descontos R$ 100,00, sem dependentes:

| Parcela | Cálculo | Valor |
|---------|---------|------:|
| INSS | 1.412,00×7,5% + 1.254,68×9% + 333,32×12% | R$ 258,82 |
| Base IRRF | 3.000,00 − 258,82 | R$ 2.741,18 |
| IRRF | 2.741,18×7,5% − 169,44 | R$ 36,15 |
| **Líquido** | 3.500,00 − 258,82 − 36,15 − 100,00 | **R$ 3.105,03** |

## 5. Compilação e execução

Comando exigido pelo edital (compila sem avisos):

```bash
gcc -Wall -Wextra -o programa main.c
```

Execução:

```bash
./programa
```

```powershell
.\programa.exe
```

O arquivo `funcionarios.dat` é criado na pasta atual ao salvar; na primeira execução o programa informa
que o arquivo ainda não existe e inicia vazio. O relatório é gravado em `relatorio_folha.txt`.

### Roteiro de demonstração automatizado

Os arquivos em [`testes/`](testes/) alimentam o menu pela entrada padrão e permitem repetir a
demonstração completa (cadastro de 6 funcionários com ampliação do vetor, busca, ordenação, remoção,
edição, consulta no arquivo, relatório, segunda execução recuperando os dados e um roteiro só de
entradas inválidas). Os logs vão para `evidencias/`.

```bash
sh testes/rodar_demo.sh
```

```powershell
powershell -ExecutionPolicy Bypass -File testes\rodar_demo.ps1
```

As capturas de tela da seção 8 são regeradas, depois desse roteiro, com
`powershell -ExecutionPolicy Bypass -File testes\gerar_capturas.ps1`.

> No Windows, use o **Windows Terminal** ou o PowerShell para ver as cores e os acentos corretamente
> (o programa ativa UTF-8 e sequências ANSI no console).

## 6. Persistência e consulta no arquivo

**Formato do `funcionarios.dat`:** um `int` com a quantidade de registros seguido dos registros. Cada
registro é gravado **campo a campo** (nunca a struct inteira, pois ela contém um ponteiro):

```
int matricula | char nome[60] | char cargo[40] | char departamento[40] |
float salario_base | float beneficios | float descontos | int dependentes |
int tam_obs | char observacoes[tam_obs]
```

Na leitura, o programa aloca `tam_obs + 1` bytes, lê o texto e grava o terminador `'\0'`.

**Consulta direta (opção 10):** como as observações têm tamanho variável, os registros não têm tamanho
fixo, então o deslocamento não pode ser `índice × sizeof`. O programa percorre o arquivo lendo apenas a
matrícula de cada registro, salta a parte fixa com `fseek(SEEK_CUR)`, lê `tam_obs` e salta a observação.
Ao encontrar a matrícula, volta ao início do registro (guardado com `ftell`) e lê somente aquele registro.

**Gravação segura:** o arquivo é escrito em `funcionarios.tmp` e só depois renomeado para
`funcionarios.dat`, de modo que uma falha no meio da gravação não corrompa os dados anteriores. Todos os
retornos de `fopen`, `fread`, `fwrite` e `fclose` são verificados, inclusive nos fluxos de erro.

**Arquivo ilegível:** se `funcionarios.dat` estiver truncado ou corrompido, o programa carrega o que conseguir,
renomeia o original para `funcionarios.bak` e avisa. Assim os registros que não puderam ser lidos não são
perdidos quando um novo `.dat` for gravado na saída.

## 7. Gerenciamento de memória

- Vetor criado com `calloc` (capacidade 4) e ampliado por `realloc` (fator 2) quando `quantidade == capacidade`.
  O novo ponteiro é guardado em variável separada: se `realloc` falhar, o vetor original é preservado.
- `observacoes` é lido caractere a caractere com buffer que cresce por `realloc`. O texto é limitado a
  `TAM_OBS_MAXIMO` (4096) caracteres, o mesmo limite aceito na leitura do arquivo, para que todo registro
  gravado possa ser carregado de volta.
- Remoção: libera `observacoes` do registro, faz `memmove` dos registros seguintes (compactação) e decrementa `quantidade`.
- `liberar_cadastro()` libera todos os campos dinâmicos e o vetor ao encerrar.
- Sem variáveis globais (apenas constantes `#define`).

### Evidência de análise de memória

Linux (Valgrind) – o script `testes/rodar_demo.sh` já executa estes comandos quando o Valgrind está instalado:

```bash
valgrind --leak-check=full --show-leak-kinds=all ./programa < testes/entrada_demo.txt
```

Alternativa com AddressSanitizer (gcc/clang com suporte a `-fsanitize=address`; o GCC MinGW do Windows **não** traz a biblioteca `libasan`):

```bash
gcc -Wall -Wextra -g -fsanitize=address -o programa_asan main.c && ./programa_asan < testes/entrada_demo.txt
```

**Evidência gerada nesta entrega (Windows):** o Dr. Memory 2.6.20434 foi instalado, mas trava na
inicialização (falha interna em `drmemorylib.dll`) no Windows 11 build 26300, em todos os modos
(`-light`, `-leaks_only`, `-unaddr_only`). Por isso a análise foi feita com um **rastreador de alocações**
([`testes/rastreador_memoria.h`](testes/rastreador_memoria.h)) injetado apenas na compilação de teste.
Ele substitui `malloc`/`calloc`/`realloc`/`free` por versões que registram cada bloco com arquivo:linha e,
ao encerrar, imprime o balanço: alocações, liberações, pico de memória, erros de uso (free duplo ou de
ponteiro desconhecido) e blocos pendentes. `main.c` não é alterado.

```bash
gcc -Wall -Wextra -g -include testes/rastreador_memoria.h -o programa_rastreado main.c
./programa_rastreado < testes/entrada_demo.txt
```

Resultado dos três cenários (logs `evidencias/memoria_0*.txt`):

| Cenário | malloc/calloc | realloc | free | pico | pendentes | erros de uso |
|---------|--------------:|--------:|-----:|-----:|----------:|-------------:|
| 1ª execução (6 cadastros, remoção, edição, relatório) | 10 | 9 | 10 | 1619 bytes | 0 | 0 |
| 2ª execução (carga do .dat) | 7 | 1 | 7 | 1454 bytes | 0 | 0 |
| Entradas inválidas | 7 | 2 | 7 | 1469 bytes | 0 | 0 |

Recomenda-se complementar com o Valgrind em Linux (comando acima) antes da entrega final.

## 8. Capturas de tela

As capturas estão em [`capturas/`](capturas/) e foram geradas pelo script
[`testes/gerar_capturas.ps1`](testes/gerar_capturas.ps1): ele executa o `programa.exe` compilado,
envia as respostas pela entrada padrão (teclado simulado), registra a saída real do programa com as
cores ANSI e o que foi digitado, e desenha esse texto em PNG com a fonte Consolas, no visual do
terminal do Windows. O conteúdo é, portanto, a saída verdadeira do programa; apenas a "fotografia" é
feita por software em vez da tecla Print Screen, o que permite refazê-las a qualquer momento:

```powershell
powershell -ExecutionPolicy Bypass -File testes\rodar_demo.ps1
powershell -ExecutionPolicy Bypass -File testes\gerar_capturas.ps1
```

| Arquivo | Conteúdo |
|---------|----------|
| `capturas/01_menu.png` | Primeira execução (arquivo inexistente) e menu principal |
| `capturas/02_cadastro.png` | Cadastro com entradas inválidas rejeitadas (letras, matrícula duplicada, dependentes fora da faixa) e mensagem de ampliação do vetor no 5º registro (`realloc` 4 → 8) |
| `capturas/03_listagem.png` | Listagem com salário líquido (6 funcionários) |
| `capturas/04_busca.png` | Busca por matrícula (1003) e por nome parcial ("an") |
| `capturas/05_edicao_remocao.png` | Remoção (1006) com compactação do vetor e edição (1004) mantendo campos com Enter |
| `capturas/06_calculo.png` | Detalhamento do salário líquido (bruto, INSS, IRRF, descontos) |
| `capturas/07_arquivo.png` | Nova execução carregando os dados do `.dat` e consulta direta no arquivo com `fseek`/`ftell` |
| `capturas/08_relatorio.png` | `relatorio_folha.txt` gerado pelo programa |
| `capturas/09_memoria.png` | Balanço do rastreador de memória: 0 blocos pendentes, 0 erros de uso (ver seção 7). O bloco aparece antes das mensagens finais porque é escrito em `stderr`, sem buffer |

![Menu principal](capturas/01_menu.png)
![Cadastro com validação e realloc](capturas/02_cadastro.png)
![Listagem](capturas/03_listagem.png)
![Busca por matrícula e nome](capturas/04_busca.png)
![Remoção e edição](capturas/05_edicao_remocao.png)
![Cálculo do salário líquido](capturas/06_calculo.png)
![Consulta direta no arquivo](capturas/07_arquivo.png)
![Relatório em texto](capturas/08_relatorio.png)
![Rastreador de memória](capturas/09_memoria.png)

## 9. Estrutura da entrega

```
FolhaSalarios_Equipe4/
├── main.c                      código-fonte único
├── README.md                   este documento
├── funcionarios.dat            arquivo binário gerado pela aplicação
├── relatorio_folha.txt         relatório em texto gerado pela aplicação
├── testes/
│   ├── entrada_demo.txt        roteiro completo (CRUD, ordenação, relatório)
│   ├── entrada_segunda_execucao.txt
│   ├── entrada_invalida.txt    entradas inválidas (letras, negativos, duplicadas)
│   ├── rastreador_memoria.h    rastreador de alocações usado só na compilação de teste
│   ├── rodar_demo.sh / rodar_demo.ps1   compilam, executam os cenários e geram evidencias/
│   └── gerar_capturas.ps1      gera as capturas de tela executando o programa (Windows)
├── evidencias/
│   ├── log_01_primeira_execucao.txt    cadastro de 6 funcionários (realloc 4→8), buscas, ordenação,
│   │                                   remoção, edição, consulta no arquivo e relatório
│   ├── log_02_segunda_execucao.txt     dados recuperados do .dat na inicialização
│   ├── log_03_entradas_invalidas.txt   letras em campos numéricos, negativos, duplicadas, textos vazios
│   ├── memoria_01..03_*.txt            mesmos cenários com o rastreador de memória (0 pendentes)
│   └── (logs do Valgrind, se executado em Linux)
└── capturas/                   01_menu.png … 09_memoria.png (seção 8)
```

Ambiente de verificação: GCC 16.2.0 (MinGW-w64 UCRT, WinLibs) no Windows 11. Compilação com
`gcc -Wall -Wextra` e também com `-std=c99 -pedantic` sem nenhum aviso.

## 10. Desafios opcionais implementados

- Ordenação por nome, salário-base e matrícula com **ponteiros para função** (`qsort` + tabela de critérios).
- **Busca binária** por matrícula em vetor previamente ordenado.
- Interface textual com **cores ANSI** e mensagens `[OK]`, `[AVISO]`, `[ERRO]`.

## 11. Contribuição de cada integrante

| Integrante | Responsabilidade | Seções de `main.c` |
|------------|------------------|--------------------|
| Felipe Carrera | Modelagem (`struct`/`typedef`, constantes), organização do arquivo único, cabeçalho e protótipos | 1 a 4 |
| Natan Fagundes | Entrada de dados robusta e validações (`ler_inteiro`, `ler_real`, `ler_texto`, `ler_confirmacao`) | 6.2 |
| Lucas Silveira | Gerenciamento de memória: vetor dinâmico (`calloc`/`realloc` com ponteiro temporário), compactação com `memmove`, campo de texto dinâmico (`ler_linha_dinamica`, `duplicar_texto`), liberação total na saída e análise de memória (`testes/rastreador_memoria.h`) | 6.2 (texto dinâmico), 6.3, 6.4 (remoção) |
| Abner Carvalho | Operações CRUD e uso de ponteiros (busca que retorna ponteiro, aritmética de ponteiros, `const`) | 6.4 |
| Wesley Rocha | Persistência binária (`fwrite`/`fread`), consulta direta com `fseek`/`ftell` e gravação segura | 6.7 |
| Keven Barbosa | Regra de negócio (INSS, IRRF, salário líquido), ordenação com ponteiros para função e busca binária | 6.5, 6.6 |
| Maria Eduarda | Relatório em texto, README, roteiros de teste, capturas de tela e apresentação | 6.7 (relatório), docs |
