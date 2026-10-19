#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "algoritmos.h"

static void *aloca(size_t bytes)
{
    void *p = calloc(1, bytes);
    if (!p) {
        fprintf(stderr, "Erro: memória insuficiente\n");
        exit(1);
    }
    return p;
}

static void nada(Simulador *s, int q) { (void)s; (void)q; }
static void libera_estado(Simulador *s) { free(s->estado); s->estado = NULL; }

/* ======================================================================
 * RANDOM: escolhe um quadro qualquer.
 * ====================================================================== */

static void random_iniciar(Simulador *s) { (void)s; }

static int random_vitima(Simulador *s)
{
    return random() % s->nquadros;
}

/* ======================================================================
 * FIFO: substitui a página carregada há mais tempo. Como os quadros são
 * preenchidos em ordem e a substituição ocorre no próprio quadro, basta
 * um ponteiro circular.
 * ====================================================================== */

static void fifo_iniciar(Simulador *s) { s->estado = aloca(sizeof(int)); }

static int fifo_vitima(Simulador *s)
{
    int *ponteiro = s->estado;
    int q = *ponteiro;
    *ponteiro = (q + 1) % s->nquadros;
    return q;
}

/* ======================================================================
 * LRU: lista duplamente encadeada ordenada por recência (cabeça = mais
 * recente). Acerto move o quadro para a cabeça; a vítima é a cauda. O(1).
 * ====================================================================== */

typedef struct {
    int cabeca, cauda;
} ListaLRU;

static void lru_iniciar(Simulador *s)
{
    ListaLRU *l = aloca(sizeof(ListaLRU));
    l->cabeca = l->cauda = -1;
    s->estado = l;
}

static void lru_desliga(Simulador *s, int q)
{
    ListaLRU *l = s->estado;
    Quadro *Q = s->quadros;

    if (Q[q].ant >= 0) Q[Q[q].ant].prox = Q[q].prox;
    else               l->cabeca = Q[q].prox;
    if (Q[q].prox >= 0) Q[Q[q].prox].ant = Q[q].ant;
    else                l->cauda = Q[q].ant;
    Q[q].ant = Q[q].prox = -1;
}

static void lru_na_frente(Simulador *s, int q)
{
    ListaLRU *l = s->estado;
    Quadro *Q = s->quadros;

    Q[q].ant = -1;
    Q[q].prox = l->cabeca;
    if (l->cabeca >= 0) Q[l->cabeca].ant = q;
    else                l->cauda = q;
    l->cabeca = q;
}

static void lru_acerto(Simulador *s, int q)
{
    lru_desliga(s, q);
    lru_na_frente(s, q);
}

static int lru_vitima(Simulador *s)
{
    int q = ((ListaLRU *)s->estado)->cauda;
    lru_desliga(s, q);
    return q;
}

/* ======================================================================
 * CLOCK (segunda chance): ponteiro circular sobre os quadros. Páginas com
 * bit R = 1 têm o bit zerado e ganham outra chance.
 * ====================================================================== */

static void clock_iniciar(Simulador *s) { s->estado = aloca(sizeof(int)); }

static int clock_vitima(Simulador *s)
{
    int *ponteiro = s->estado;
    int q;

    while (s->quadros[*ponteiro].referenciado) {
        s->quadros[*ponteiro].referenciado = 0;
        *ponteiro = (*ponteiro + 1) % s->nquadros;
    }
    q = *ponteiro;
    *ponteiro = (q + 1) % s->nquadros;
    return q;
}

/* ======================================================================
 * Heap binário indexado, usado pelo LFU e pelo OPT. Cada quadro guarda sua
 * posição no heap (pos_heap), o que permite reposicioná-lo em O(log n)
 * quando sua prioridade muda. A raiz é sempre a próxima vítima.
 * ====================================================================== */

typedef int (*Prioridade)(const Quadro *a, const Quadro *b); /* a sai antes de b? */

typedef struct {
    int *v;
    int n;
    Prioridade antes;
} Heap;

static void heap_troca(Heap *h, Quadro *Q, int i, int j)
{
    int t = h->v[i];
    h->v[i] = h->v[j];
    h->v[j] = t;
    Q[h->v[i]].pos_heap = i;
    Q[h->v[j]].pos_heap = j;
}

static void heap_sobe(Heap *h, Quadro *Q, int i)
{
    while (i > 0) {
        int pai = (i - 1) / 2;
        if (!h->antes(&Q[h->v[i]], &Q[h->v[pai]]))
            break;
        heap_troca(h, Q, i, pai);
        i = pai;
    }
}

static void heap_desce(Heap *h, Quadro *Q, int i)
{
    for (;;) {
        int e = 2 * i + 1, d = e + 1, m = i;
        if (e < h->n && h->antes(&Q[h->v[e]], &Q[h->v[m]])) m = e;
        if (d < h->n && h->antes(&Q[h->v[d]], &Q[h->v[m]])) m = d;
        if (m == i)
            break;
        heap_troca(h, Q, i, m);
        i = m;
    }
}

/* Insere o quadro no heap ou corrige sua posição após mudança de prioridade. */
static void heap_atualiza(Simulador *s, int q)
{
    Heap *h = s->estado;
    Quadro *Q = s->quadros;

    if (Q[q].pos_heap < 0) {
        h->v[h->n] = q;
        Q[q].pos_heap = h->n++;
        heap_sobe(h, Q, Q[q].pos_heap);
    } else {
        heap_sobe(h, Q, Q[q].pos_heap);
        heap_desce(h, Q, Q[q].pos_heap);
    }
}

static int heap_vitima(Simulador *s)
{
    /* A vítima continua no heap; carregou() a reposiciona com os novos dados. */
    return ((Heap *)s->estado)->v[0];
}

static void heap_iniciar(Simulador *s, Prioridade p)
{
    Heap *h = aloca(sizeof(Heap));
    h->v = aloca(s->nquadros * sizeof(int));
    h->antes = p;
    s->estado = h;
}

static void heap_finalizar(Simulador *s)
{
    Heap *h = s->estado;
    free(h->v);
    free(h);
    s->estado = NULL;
}

/* ======================================================================
 * LFU: sai a página com menos acessos desde que foi carregada; empate é
 * resolvido pelo acesso mais antigo (LRU).
 * ====================================================================== */

static int lfu_antes(const Quadro *a, const Quadro *b)
{
    if (a->frequencia != b->frequencia)
        return a->frequencia < b->frequencia;
    return a->ultimo_acesso < b->ultimo_acesso;
}

static void lfu_iniciar(Simulador *s) { heap_iniciar(s, lfu_antes); }

/* ======================================================================
 * OPT (Belady): sai a página cujo próximo uso está mais distante no
 * futuro. Não é implementável num SO real, mas serve como limite inferior
 * de faltas. O próximo uso de cada acesso é pré-calculado em main.c.
 * ====================================================================== */

static int opt_antes(const Quadro *a, const Quadro *b)
{
    return a->proximo_uso > b->proximo_uso;
}

static void opt_iniciar(Simulador *s) { heap_iniciar(s, opt_antes); }

/* ====================================================================== */

static const Algoritmo algoritmos[] = {
    { "random", 0, random_iniciar, nada,         nada,          random_vitima, NULL },
    { "fifo",   0, fifo_iniciar,   nada,         nada,          fifo_vitima,   libera_estado },
    { "lru",    0, lru_iniciar,    lru_acerto,   lru_na_frente, lru_vitima,    libera_estado },
    { "clock",  0, clock_iniciar,  nada,         nada,          clock_vitima,  libera_estado },
    { "lfu",    0, lfu_iniciar,    heap_atualiza, heap_atualiza, heap_vitima,  heap_finalizar },
    { "opt",    1, opt_iniciar,    heap_atualiza, heap_atualiza, heap_vitima,  heap_finalizar },
};

#define NALG ((int)(sizeof(algoritmos) / sizeof(algoritmos[0])))

const Algoritmo *algoritmo_por_nome(const char *nome)
{
    int i;
    for (i = 0; i < NALG; i++)
        if (!strcmp(algoritmos[i].nome, nome))
            return &algoritmos[i];
    return NULL;
}

void algoritmos_listar(FILE *saida)
{
    int i;
    for (i = 0; i < NALG; i++)
        fprintf(saida, "%s%s", i ? ", " : "", algoritmos[i].nome);
    fprintf(saida, "\n");
}
