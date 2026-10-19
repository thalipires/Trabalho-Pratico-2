#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "tabela.h"

static void *aloca(TabelaPaginas *t, size_t bytes)
{
    void *p = malloc(bytes);
    if (!p) {
        fprintf(stderr, "Erro: memória insuficiente para a tabela de páginas\n");
        exit(1);
    }
    t->bytes += bytes;
    t->tabelas++;
    return p;
}

/* ---------- Tabela densa ---------- */

static void densa_criar(TabelaPaginas *t)
{
    size_t n = (size_t)1 << t->bits_pagina;
    t->densa = aloca(t, n * sizeof(int));
    memset(t->densa, 0xff, n * sizeof(int));   /* todas as entradas = -1 */
}

/* ---------- Tabela hierárquica ---------- */

/* Nós internos são vetores de ponteiros; o último nível guarda quadros. */
static void *hier_novo_no(TabelaPaginas *t, int nivel)
{
    size_t n = (size_t)1 << t->bits[nivel];
    if (nivel == t->niveis - 1) {
        int *folha = aloca(t, n * sizeof(int));
        memset(folha, 0xff, n * sizeof(int));
        return folha;
    } else {
        void **no = aloca(t, n * sizeof(void *));
        memset(no, 0, n * sizeof(void *));
        return no;
    }
}

static void hier_criar(TabelaPaginas *t, int niveis)
{
    unsigned b = t->bits_pagina, resto;
    int l;

    t->niveis = niveis;
    /* Divide os bits igualmente; o nível mais alto fica com a sobra. */
    resto = b;
    for (l = niveis - 1; l > 0; l--) {
        t->bits[l] = b / niveis;
        resto -= t->bits[l];
    }
    t->bits[0] = resto;

    t->desloc[niveis - 1] = 0;
    for (l = niveis - 2; l >= 0; l--)
        t->desloc[l] = t->desloc[l + 1] + t->bits[l + 1];

    t->raiz = hier_novo_no(t, 0);
}

static unsigned hier_indice(const TabelaPaginas *t, unsigned pagina, int nivel)
{
    return (pagina >> t->desloc[nivel]) & ((1u << t->bits[nivel]) - 1);
}

/* Retorna a entrada da folha correspondente à página. Se criar == 0 e algum
 * nível intermediário não existir, retorna NULL. */
static int *hier_entrada(TabelaPaginas *t, unsigned pagina, int criar,
                         unsigned long *custo)
{
    void *no = t->raiz;
    int l;

    for (l = 0; l < t->niveis - 1; l++) {
        void **v = no;
        unsigned i = hier_indice(t, pagina, l);
        (*custo)++;
        if (!v[i]) {
            if (!criar)
                return NULL;
            v[i] = hier_novo_no(t, l + 1);
        }
        no = v[i];
    }
    (*custo)++;
    return &((int *)no)[hier_indice(t, pagina, t->niveis - 1)];
}

static void hier_liberar(TabelaPaginas *t, void *no, int nivel)
{
    if (nivel < t->niveis - 1) {
        void **v = no;
        size_t i, n = (size_t)1 << t->bits[nivel];
        for (i = 0; i < n; i++)
            if (v[i])
                hier_liberar(t, v[i], nivel + 1);
    }
    free(no);
}

/* ---------- Tabela invertida ---------- */

static void inv_criar(TabelaPaginas *t, int nquadros)
{
    unsigned tam;
    int i;

    t->nquadros = nquadros;
    /* Tabela de âncoras com tamanho = potência de 2 >= nº de quadros,
     * para manter o fator de carga <= 1. */
    t->bits_hash = 1;
    while ((1u << t->bits_hash) < (unsigned)nquadros)
        t->bits_hash++;
    tam = 1u << t->bits_hash;

    t->ancora = aloca(t, tam * sizeof(int));
    for (i = 0; i < (int)tam; i++)
        t->ancora[i] = -1;
    t->inv = aloca(t, nquadros * sizeof(EntradaInvertida));
    for (i = 0; i < nquadros; i++)
        t->inv[i].prox = -1;
}

static unsigned inv_hash(const TabelaPaginas *t, unsigned pagina)
{
    /* hash multiplicativo de Knuth */
    return (pagina * 2654435761u) >> (32 - t->bits_hash);
}

/* ---------- Interface ---------- */

TabelaPaginas *tp_criar(TipoTabela tipo, unsigned bits_pagina, int nquadros)
{
    TabelaPaginas *t = calloc(1, sizeof(TabelaPaginas));
    if (!t) {
        fprintf(stderr, "Erro: memória insuficiente\n");
        exit(1);
    }
    t->tipo = tipo;
    t->bits_pagina = bits_pagina;

    switch (tipo) {
    case TP_DENSA:     densa_criar(t); break;
    case TP_2NIVEIS:   hier_criar(t, 2); break;
    case TP_3NIVEIS:   hier_criar(t, 3); break;
    case TP_INVERTIDA: inv_criar(t, nquadros); break;
    }
    return t;
}

void tp_destruir(TabelaPaginas *t)
{
    switch (t->tipo) {
    case TP_DENSA:
        free(t->densa);
        break;
    case TP_2NIVEIS:
    case TP_3NIVEIS:
        hier_liberar(t, t->raiz, 0);
        break;
    case TP_INVERTIDA:
        free(t->ancora);
        free(t->inv);
        break;
    }
    free(t);
}

/* Busca sem atualizar as estatísticas; o custo (entradas lidas) é somado em *custo. */
static int buscar(TabelaPaginas *t, unsigned pagina, unsigned long *custo)
{
    switch (t->tipo) {
    case TP_DENSA:
        (*custo)++;
        return t->densa[pagina];
    case TP_2NIVEIS:
    case TP_3NIVEIS: {
        int *e = hier_entrada(t, pagina, 0, custo);
        return e ? *e : -1;
    }
    case TP_INVERTIDA: {
        int q;
        (*custo)++;                         /* leitura da âncora */
        for (q = t->ancora[inv_hash(t, pagina)]; q >= 0; q = t->inv[q].prox) {
            (*custo)++;
            if (t->inv[q].pagina == pagina)
                return q;
        }
        return -1;
    }
    }
    return -1;
}

int tp_busca(TabelaPaginas *t, unsigned pagina)
{
    t->consultas++;
    return buscar(t, pagina, &t->acessos_memoria);
}

void tp_insere(TabelaPaginas *t, unsigned pagina, int quadro)
{
    unsigned long lixo = 0;

    switch (t->tipo) {
    case TP_DENSA:
        t->densa[pagina] = quadro;
        break;
    case TP_2NIVEIS:
    case TP_3NIVEIS:
        *hier_entrada(t, pagina, 1, &lixo) = quadro;
        break;
    case TP_INVERTIDA: {
        unsigned h = inv_hash(t, pagina);
        t->inv[quadro].pagina = pagina;
        t->inv[quadro].prox = t->ancora[h];
        t->ancora[h] = quadro;
        break;
    }
    }
}

void tp_remove(TabelaPaginas *t, unsigned pagina)
{
    unsigned long lixo = 0;

    switch (t->tipo) {
    case TP_DENSA:
        t->densa[pagina] = -1;
        break;
    case TP_2NIVEIS:
    case TP_3NIVEIS: {
        int *e = hier_entrada(t, pagina, 0, &lixo);
        if (e)
            *e = -1;
        break;
    }
    case TP_INVERTIDA: {
        int *elo = &t->ancora[inv_hash(t, pagina)];
        while (*elo >= 0) {
            if (t->inv[*elo].pagina == pagina) {
                int q = *elo;
                *elo = t->inv[q].prox;
                t->inv[q].prox = -1;
                return;
            }
            elo = &t->inv[*elo].prox;
        }
        break;
    }
    }
}

static double agora_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e9 + ts.tv_nsec;
}

double tp_medir_consulta(TabelaPaginas *t, const unsigned *paginas, unsigned long n)
{
    const int rodadas = 3;
    double melhor = -1;
    unsigned long i, custo = 0;
    volatile long soma = 0;     /* impede o compilador de descartar as buscas */
    int r;

    if (n == 0)
        return 0;
    /* Usa a melhor de algumas rodadas para reduzir ruído do sistema. */
    for (r = 0; r < rodadas; r++) {
        double ini = agora_ns(), dt;
        long s = 0;
        for (i = 0; i < n; i++)
            s += buscar(t, paginas[i], &custo);
        dt = agora_ns() - ini;
        soma += s;
        if (melhor < 0 || dt < melhor)
            melhor = dt;
    }
    return melhor / n;
}

const char *tp_nome(TipoTabela tipo)
{
    switch (tipo) {
    case TP_DENSA:     return "densa";
    case TP_2NIVEIS:   return "2niveis";
    case TP_3NIVEIS:   return "3niveis";
    case TP_INVERTIDA: return "invertida";
    }
    return "?";
}

int tp_tipo_por_nome(const char *nome, TipoTabela *tipo)
{
    if (!strcmp(nome, "densa"))     { *tipo = TP_DENSA;     return 1; }
    if (!strcmp(nome, "2niveis"))   { *tipo = TP_2NIVEIS;   return 1; }
    if (!strcmp(nome, "3niveis"))   { *tipo = TP_3NIVEIS;   return 1; }
    if (!strcmp(nome, "invertida")) { *tipo = TP_INVERTIDA; return 1; }
    return 0;
}
