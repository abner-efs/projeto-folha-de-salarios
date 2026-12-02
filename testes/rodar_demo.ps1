# Roteiro de demonstracao (Windows / PowerShell).
# Compila, executa o programa com as entradas de testes\ e guarda os logs em evidencias\.
# Uso:  powershell -ExecutionPolicy Bypass -File testes\rodar_demo.ps1
# (mensagens sem acento de proposito: o Windows PowerShell 5.1 nao le UTF-8 sem BOM)

$raiz = Join-Path $PSScriptRoot '..'
Set-Location $raiz
New-Item -ItemType Directory -Force -Path evidencias | Out-Null

Write-Host "== Compilando (gcc -Wall -Wextra) =="
gcc -Wall -Wextra -o programa main.c
if ($LASTEXITCODE -ne 0) { Write-Host "Falha na compilacao."; exit 1 }

if (Test-Path funcionarios.dat) { Remove-Item funcionarios.dat }

Write-Host "== 1a execucao: cadastro, CRUD, ordenacao, relatorio =="
cmd /c ".\programa.exe < testes\entrada_demo.txt > evidencias\log_01_primeira_execucao.txt 2>&1"

Write-Host "== 2a execucao: dados recuperados do arquivo binario =="
cmd /c ".\programa.exe < testes\entrada_segunda_execucao.txt > evidencias\log_02_segunda_execucao.txt 2>&1"

Write-Host "== 3a execucao: entradas invalidas =="
cmd /c ".\programa.exe < testes\entrada_invalida.txt > evidencias\log_03_entradas_invalidas.txt 2>&1"

Write-Host "== Analise de memoria com o rastreador (testes\rastreador_memoria.h) =="
gcc -Wall -Wextra -g -include testes/rastreador_memoria.h -o programa_rastreado main.c
if ($LASTEXITCODE -ne 0) { Write-Host "Falha na compilacao do rastreador."; exit 1 }
if (Test-Path funcionarios.dat) { Remove-Item funcionarios.dat }
cmd /c ".\programa_rastreado.exe < testes\entrada_demo.txt > evidencias\memoria_01_primeira_execucao.txt 2>&1"
cmd /c ".\programa_rastreado.exe < testes\entrada_segunda_execucao.txt > evidencias\memoria_02_segunda_execucao.txt 2>&1"
cmd /c ".\programa_rastreado.exe < testes\entrada_invalida.txt > evidencias\memoria_03_entradas_invalidas.txt 2>&1"
Get-Content evidencias\memoria_0*.txt | Select-String -Pattern 'RESULTADO' | ForEach-Object { $_.Line }

Write-Host "Concluido. Veja evidencias\, funcionarios.dat e relatorio_folha.txt."
