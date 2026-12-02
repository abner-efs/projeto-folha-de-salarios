#!/bin/sh
# Roteiro de demonstração (Linux / macOS / WSL).
# Compila, executa o programa com as entradas de testes/ e guarda os logs em evidencias/.
# Uso:  sh testes/rodar_demo.sh
set -e
cd "$(dirname "$0")/.."
mkdir -p evidencias

echo "== Compilando (gcc -Wall -Wextra) =="
gcc -Wall -Wextra -o programa main.c

rm -f funcionarios.dat

echo "== 1ª execução: cadastro, CRUD, ordenação, relatório =="
./programa < testes/entrada_demo.txt > evidencias/log_01_primeira_execucao.txt 2>&1

echo "== 2ª execução: dados recuperados do arquivo binário =="
./programa < testes/entrada_segunda_execucao.txt > evidencias/log_02_segunda_execucao.txt 2>&1

echo "== 3ª execução: entradas inválidas =="
./programa < testes/entrada_invalida.txt > evidencias/log_03_entradas_invalidas.txt 2>&1

echo "== Análise de memória com o rastreador (testes/rastreador_memoria.h) =="
gcc -Wall -Wextra -g -include testes/rastreador_memoria.h -o programa_rastreado main.c
rm -f funcionarios.dat
./programa_rastreado < testes/entrada_demo.txt > evidencias/memoria_01_primeira_execucao.txt 2>&1
./programa_rastreado < testes/entrada_segunda_execucao.txt > evidencias/memoria_02_segunda_execucao.txt 2>&1
./programa_rastreado < testes/entrada_invalida.txt > evidencias/memoria_03_entradas_invalidas.txt 2>&1
grep -h RESULTADO evidencias/memoria_0*.txt

if command -v valgrind >/dev/null 2>&1; then
    echo "== Valgrind =="
    rm -f funcionarios.dat
    valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes \
        ./programa < testes/entrada_demo.txt > /dev/null 2> evidencias/valgrind_entrada_demo.txt
    valgrind --leak-check=full --show-leak-kinds=all \
        ./programa < testes/entrada_segunda_execucao.txt > /dev/null 2> evidencias/valgrind_segunda_execucao.txt
    valgrind --leak-check=full --show-leak-kinds=all \
        ./programa < testes/entrada_invalida.txt > /dev/null 2> evidencias/valgrind_entradas_invalidas.txt
    echo "Logs do Valgrind em evidencias/"
else
    echo "Valgrind não encontrado; alternativa: gcc -Wall -Wextra -g -fsanitize=address -o programa_asan main.c"
fi

echo "Concluído. Veja evidencias/, funcionarios.dat e relatorio_folha.txt."
