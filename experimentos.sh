#!/bin/sh
# Roda todos os experimentos e grava os resultados em resultados.csv.
#
# Uso: ./experimentos.sh [arquivos .log...]
# Sem argumentos, usa logs/*.log (os 4 programas fornecidos) e testes/*.log.
#
# Experimentos:
#   1. memória variando de 128 KB a 16 MB, páginas de 4 KB  (tabela densa)
#   2. memória fixa (MEM_FIXA), páginas de 2 KB a 64 KB     (tabela densa)
#   3. os 4 tipos de tabela, nas configurações do experimento 2 (só LRU)

ALGS="random fifo lru clock lfu opt"
MEMS="128 256 512 1024 2048 4096 8192 16384"
PAGS="2 4 8 16 32 64"
TABS="densa 2niveis 3niveis invertida"
MEM_FIXA=1024
SAIDA=resultados.csv

[ -x ./simulador ] || make simulador || exit 1

if [ $# -gt 0 ]; then
    LOGS="$*"
else
    LOGS=$(ls logs/*.log testes/*.log 2>/dev/null | grep -v livro.log)
fi

echo "experimento,arquivo,algoritmo,pagina_kb,memoria_kb,tabela,quadros,acessos,paginas_lidas,paginas_escritas,taxa_faltas,bytes_tabela,entradas_por_consulta,ns_por_consulta,tempo_s" > $SAIDA

for log in $LOGS; do
    echo "== $log"
    for alg in $ALGS; do
        for mem in $MEMS; do
            printf "memoria," >> $SAIDA
            ./simulador $alg "$log" 4 $mem -c >> $SAIDA
        done
        for pag in $PAGS; do
            printf "pagina," >> $SAIDA
            ./simulador $alg "$log" $pag $MEM_FIXA -c >> $SAIDA
        done
    done
    for tab in $TABS; do
        for pag in $PAGS; do
            printf "tabela," >> $SAIDA
            ./simulador lru "$log" $pag $MEM_FIXA -t $tab -c >> $SAIDA
        done
    done
done

echo "Resultados em $SAIDA"
