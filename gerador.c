/* Gerador de arquivos de acesso à memória com padrões controlados.
 *
 * Uso: gerador <padrao> <n_acessos> [semente] > saida.log
 *
 * Padrões (páginas de referência de 4 KB):
 *   sequencial  varre uma região de 8 MB palavra a palavra, repetidamente
 *   aleatorio   endereços uniformes numa região de 64 MB (sem localidade)
 *   localidade  90% dos acessos num conjunto quente de 32 páginas que muda
 *               de lugar a cada 1/8 do trace; 10% espalhados
 *   laco        percorre ciclicamente 40 páginas (160 KB), um pouco mais
 *               do que cabe em 128 KB: caso patológico do LRU/FIFO
 *   zipf        popularidade das páginas segue lei de Zipf (s = 1) sobre
 *               4096 páginas: poucas páginas muito acessadas
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PAGINA 4096u

static unsigned aleatorio32(void)
{
    return ((unsigned)random() << 1) ^ (unsigned)random();
}

/* 30% dos acessos são escritas */
static char rw(void)
{
    return (random() % 100) < 30 ? 'W' : 'R';
}

static void emite(unsigned addr)
{
    printf("%08x %c\n", addr & ~3u, rw());
}

int main(int argc, char *argv[])
{
    const char *padrao;
    long n, i;

    if (argc < 3) {
        fprintf(stderr, "Uso: %s <sequencial|aleatorio|localidade|laco|zipf> "
                        "<n_acessos> [semente]\n", argv[0]);
        return 1;
    }
    padrao = argv[1];
    n = atol(argv[2]);
    srandom(argc > 3 ? (unsigned)atoi(argv[3]) : 1);

    if (!strcmp(padrao, "sequencial")) {
        const unsigned base = 0x10000000u, tam = 8u << 20;
        for (i = 0; i < n; i++)
            emite(base + (unsigned)(i * 4) % tam);

    } else if (!strcmp(padrao, "aleatorio")) {
        const unsigned base = 0x20000000u, tam = 64u << 20;
        for (i = 0; i < n; i++)
            emite(base + aleatorio32() % tam);

    } else if (!strcmp(padrao, "localidade")) {
        const unsigned base = 0x30000000u, npag = 16384, quente = 32;
        unsigned inicio = 0;
        long fase = n / 8 > 0 ? n / 8 : 1;
        for (i = 0; i < n; i++) {
            unsigned pag;
            if (i % fase == 0)
                inicio = aleatorio32() % (npag - quente);
            if (random() % 100 < 90)
                pag = inicio + random() % quente;
            else
                pag = aleatorio32() % npag;
            emite(base + pag * PAGINA + random() % PAGINA);
        }

    } else if (!strcmp(padrao, "laco")) {
        const unsigned base = 0x40000000u, npag = 40;
        for (i = 0; i < n; i++)
            emite(base + (unsigned)(i % npag) * PAGINA + random() % PAGINA);

    } else if (!strcmp(padrao, "zipf")) {
        const unsigned base = 0x50000000u, npag = 4096;
        double *acum = malloc(npag * sizeof(double)), soma = 0;
        unsigned *perm = malloc(npag * sizeof(unsigned)), k;
        if (!acum || !perm)
            return 1;
        /* distribuição acumulada de Zipf */
        for (k = 0; k < npag; k++) {
            soma += 1.0 / (k + 1);
            acum[k] = soma;
        }
        /* embaralha para que as páginas populares não sejam vizinhas */
        for (k = 0; k < npag; k++)
            perm[k] = k;
        for (k = npag - 1; k > 0; k--) {
            unsigned j = random() % (k + 1), t = perm[k];
            perm[k] = perm[j];
            perm[j] = t;
        }
        for (i = 0; i < n; i++) {
            double u = (double)random() / RAND_MAX * soma;
            unsigned lo = 0, hi = npag - 1;
            while (lo < hi) {           /* busca binária na acumulada */
                unsigned m = (lo + hi) / 2;
                if (acum[m] < u) lo = m + 1;
                else hi = m;
            }
            emite(base + perm[lo] * PAGINA + random() % PAGINA);
        }
        free(acum);
        free(perm);

    } else {
        fprintf(stderr, "Padrão desconhecido: %s\n", padrao);
        return 1;
    }
    return 0;
}
