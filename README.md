# TP2 – Simulador de Memória Virtual

## Compilar e testar

    make            # gera ./simulador e ./gerador
    make teste      # confere FIFO/LRU/OPT na sequência clássica do livro, nas 4 tabelas
    make traces     # gera os traces sintéticos em testes/ (1 milhão de acessos cada)

## Executar

    ./simulador <algoritmo> <arquivo.log> <pagina_kb> <memoria_kb> [opções]

Algoritmos: `random`, `fifo`, `lru`, `clock`, `lfu`, `opt`

Opções:

- `-t densa|2niveis|3niveis|invertida`: tipo de tabela de páginas (padrão: densa)
- `-d`: modo depuração, com uma linha por acesso
- `-s N`: semente do `random` (padrão 42)
- `-c`: saída em uma linha CSV, usada pelo script de experimentos

## Experimentos

Coloque os logs fornecidos (compilador, matriz, compressor, simulador) em `logs/` e rode:

    ./experimentos.sh        # gera resultados.csv
    python3 graficos.py      # gera os PNGs em graficos/

## Arquivos

| Arquivo | Conteúdo |
|---|---|
| `main.c` | argumentos, leitura do trace, pré-cálculo do OPT, relatório |
| `sim.c`, `sim.h` | estrutura dos quadros e laço de acesso (acerto, falta, substituição) |
| `algoritmos.c`, `algoritmos.h` | os algoritmos de substituição, todos atrás da mesma interface `Algoritmo` |
| `tabela.c`, `tabela.h` | tabelas densa, hierárquica de 2 e 3 níveis e invertida |
| `gerador.c` | gerador de traces sintéticos |
