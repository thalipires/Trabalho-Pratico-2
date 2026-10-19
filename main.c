#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sim.h"
#include "tabela.h"
#include "algoritmos.h"

/* Trace completo carregado em memória (necessário para o OPT e para medir
 * o tempo de consulta da tabela de páginas). */
typedef struct {
    unsigned *enderecos;
    char *escrita;
    unsigned long n;
} Trace;

static void uso(const char *prog)
{
    fprintf(stderr,
            "Uso: %s <algoritmo> <arquivo.log> <pagina_kb> <memoria_kb> [opções]\n"
            "Algoritmos: ", prog);
    algoritmos_listar(stderr);
    fprintf(stderr,
            "Opções:\n"
            "  -t <tabela>   densa (padrão), 2niveis, 3niveis ou invertida\n"
            "  -d [nível]    modo depuração: uma linha por acesso\n"
            "  -s <semente>  semente do gerador aleatório (padrão 42)\n"
            "  -c            imprime uma linha CSV em vez do relatório\n");
    exit(1);
}

static void le_trace(const char *nome, Trace *tr)
{
    FILE *f = fopen(nome, "r");
    unsigned long cap = 1 << 16;
    unsigned addr;
    char rw;

    if (!f) {
        perror(nome);
        exit(1);
    }
    tr->n = 0;
    tr->enderecos = malloc(cap * sizeof(unsigned));
    tr->escrita = malloc(cap);
    while (fscanf(f, "%x %c", &addr, &rw) == 2) {
        if (tr->n == cap) {
            cap *= 2;
            tr->enderecos = realloc(tr->enderecos, cap * sizeof(unsigned));
            tr->escrita = realloc(tr->escrita, cap);
        }
        if (!tr->enderecos || !tr->escrita) {
            fprintf(stderr, "Erro: memória insuficiente para o trace\n");
            exit(1);
        }
        tr->enderecos[tr->n] = addr;
        tr->escrita[tr->n] = (rw == 'W' || rw == 'w');
        tr->n++;
    }
    fclose(f);
}

/* Para cada acesso i, calcula o índice do próximo acesso à mesma página
 * (NUNCA se não houver), percorrendo o trace de trás para frente. */
static unsigned long *calcula_proximo_uso(const unsigned *paginas, unsigned long n,
                                          unsigned bits_pagina)
{
    size_t npag = (size_t)1 << bits_pagina;
    unsigned long *ultimo = malloc(npag * sizeof(unsigned long));
    unsigned long *prox = malloc((n ? n : 1) * sizeof(unsigned long));
    unsigned long i;

    if (!ultimo || !prox) {
        fprintf(stderr, "Erro: memória insuficiente para o OPT\n");
        exit(1);
    }
    for (i = 0; i < npag; i++)
        ultimo[i] = NUNCA;
    for (i = n; i-- > 0; ) {
        prox[i] = ultimo[paginas[i]];
        ultimo[paginas[i]] = i;
    }
    free(ultimo);
    return prox;
}

int main(int argc, char *argv[])
{
    const Algoritmo *alg;
    const char *arquivo;
    unsigned pagina_kb, memoria_kb, s, tmp, bits_pagina;
    TipoTabela tipo = TP_DENSA;
    int debug = 0, csv = 0, nquadros, i;
    unsigned semente = 42;
    Trace tr;
    unsigned *paginas;
    unsigned long *prox_uso = NULL, k;
    TabelaPaginas *tabela;
    Simulador sim;
    clock_t ini;
    double tempo_sim, ns_consulta;

    if (argc < 5)
        uso(argv[0]);

    alg = algoritmo_por_nome(argv[1]);
    if (!alg) {
        fprintf(stderr, "Algoritmo desconhecido: %s\n", argv[1]);
        uso(argv[0]);
    }
    arquivo = argv[2];
    pagina_kb = (unsigned)atoi(argv[3]);
    memoria_kb = (unsigned)atoi(argv[4]);

    for (i = 5; i < argc; i++) {
        if (!strcmp(argv[i], "-t") && i + 1 < argc) {
            if (!tp_tipo_por_nome(argv[++i], &tipo)) {
                fprintf(stderr, "Tabela desconhecida: %s\n", argv[i]);
                uso(argv[0]);
            }
        } else if (!strcmp(argv[i], "-d") || !strcmp(argv[i], "debug")) {
            debug = 1;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9')
                debug = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "-s") && i + 1 < argc) {
            semente = (unsigned)strtoul(argv[++i], NULL, 10);
        } else if (!strcmp(argv[i], "-c")) {
            csv = 1;
        } else {
            uso(argv[0]);
        }
    }

    if (pagina_kb == 0 || memoria_kb < pagina_kb) {
        fprintf(stderr, "Erro: a memória deve comportar ao menos uma página\n");
        return 1;
    }
    nquadros = memoria_kb / pagina_kb;

    /* s = log2(tamanho da página em bytes) */
    tmp = pagina_kb * 1024;
    s = 0;
    while (tmp > 1) {
        tmp >>= 1;
        s++;
    }
    bits_pagina = 32 - s;

    le_trace(arquivo, &tr);
    paginas = malloc((tr.n ? tr.n : 1) * sizeof(unsigned));
    for (k = 0; k < tr.n; k++)
        paginas[k] = tr.enderecos[k] >> s;

    if (alg->precisa_futuro)
        prox_uso = calcula_proximo_uso(paginas, tr.n, bits_pagina);

    srandom(semente);
    tabela = tp_criar(tipo, bits_pagina, nquadros);
    sim_iniciar(&sim, alg, tabela, nquadros, prox_uso, debug);

    if (!csv)
        printf("Executando o simulador...\n");

    ini = clock();
    for (k = 0; k < tr.n; k++)
        sim_acesso(&sim, tr.enderecos[k], paginas[k], tr.escrita[k]);
    tempo_sim = (double)(clock() - ini) / CLOCKS_PER_SEC;

    ns_consulta = tp_medir_consulta(tabela, paginas, tr.n);

    if (csv) {
        printf("%s,%s,%u,%u,%s,%d,%lu,%lu,%lu,%.6f,%lu,%.3f,%.3f,%.4f\n",
               arquivo, alg->nome, pagina_kb, memoria_kb, tp_nome(tipo), nquadros,
               sim.acessos, sim.faltas, sim.paginas_escritas,
               sim.acessos ? (double)sim.faltas / sim.acessos : 0.0,
               (unsigned long)tabela->bytes,
               tabela->consultas ? (double)tabela->acessos_memoria / tabela->consultas : 0.0,
               ns_consulta, tempo_sim);
    } else {
        printf("Arquivo de entrada: %s\n", arquivo);
        printf("Tamanho da memória: %u KB\n", memoria_kb);
        printf("Tamanho das páginas: %u KB\n", pagina_kb);
        printf("Técnica de reposição: %s\n", alg->nome);
        printf("Total de acessos à memória: %lu\n", sim.acessos);
        printf("Páginas lidas: %lu\n", sim.faltas);
        printf("Páginas escritas: %lu\n", sim.paginas_escritas);
        printf("\n");
        printf("Quadros de memória: %d\n", nquadros);
        printf("Taxa de faltas: %.4f%%\n",
               sim.acessos ? 100.0 * sim.faltas / sim.acessos : 0.0);
        printf("Tabela de páginas: %s\n", tp_nome(tipo));
        printf("Memória da tabela: %lu bytes (%.1f KB, %lu vetores alocados)\n",
               (unsigned long)tabela->bytes, tabela->bytes / 1024.0, tabela->tabelas);
        printf("Entradas lidas por consulta: %.3f\n",
               tabela->consultas ? (double)tabela->acessos_memoria / tabela->consultas : 0.0);
        printf("Tempo médio por consulta: %.2f ns\n", ns_consulta);
        printf("Tempo de simulação: %.3f s\n", tempo_sim);
    }

    sim_finalizar(&sim);
    tp_destruir(tabela);
    free(prox_uso);
    free(paginas);
    free(tr.enderecos);
    free(tr.escrita);
    return 0;
}
