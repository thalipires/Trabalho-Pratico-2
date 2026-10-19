#include <stdio.h>
#include <stdlib.h>
#include "sim.h"

void sim_iniciar(Simulador *s, const Algoritmo *alg, TabelaPaginas *t,
                 int nquadros, const unsigned long *prox_uso, int debug)
{
    int i;

    s->quadros = calloc(nquadros, sizeof(Quadro));
    if (!s->quadros) {
        fprintf(stderr, "Erro: memória insuficiente\n");
        exit(1);
    }
    for (i = 0; i < nquadros; i++) {
        s->quadros[i].pos_heap = -1;
        s->quadros[i].ant = s->quadros[i].prox = -1;
    }
    s->nquadros = nquadros;
    s->ocupados = 0;
    s->tempo = 0;
    s->idx = 0;
    s->alg = alg;
    s->tabela = t;
    s->prox_uso = prox_uso;
    s->estado = NULL;
    s->debug = debug;
    s->acessos = s->leituras = s->escritas = 0;
    s->faltas = s->paginas_escritas = 0;

    alg->iniciar(s);
}

void sim_acesso(Simulador *s, unsigned addr, unsigned pagina, int escrita)
{
    Quadro *f;
    int q;

    s->tempo++;
    s->acessos++;
    if (escrita)
        s->escritas++;
    else
        s->leituras++;

    q = tp_busca(s->tabela, pagina);

    if (q >= 0) {
        /* Acerto: atualiza os bits de controle do quadro. */
        f = &s->quadros[q];
        f->referenciado = 1;
        f->ultimo_acesso = s->tempo;
        f->frequencia++;
        if (escrita)
            f->sujo = 1;
        if (s->prox_uso)
            f->proximo_uso = s->prox_uso[s->idx];
        s->alg->acerto(s, q);

        if (s->debug)
            printf("[%lu] %08x %c pag %x: acerto no quadro %d\n",
                   s->tempo, addr, escrita ? 'W' : 'R', pagina, q);
    } else {
        /* Falta de página: usa um quadro livre ou substitui uma página. */
        s->faltas++;

        if (s->ocupados < s->nquadros) {
            q = s->ocupados++;
            if (s->debug)
                printf("[%lu] %08x %c pag %x: falta, carregada no quadro livre %d\n",
                       s->tempo, addr, escrita ? 'W' : 'R', pagina, q);
        } else {
            Quadro *v;
            q = s->alg->vitima(s);
            v = &s->quadros[q];
            if (v->sujo)
                s->paginas_escritas++;
            tp_remove(s->tabela, v->pagina);
            if (s->debug)
                printf("[%lu] %08x %c pag %x: falta, substitui pag %x no quadro %d%s\n",
                       s->tempo, addr, escrita ? 'W' : 'R', pagina, v->pagina, q,
                       v->sujo ? " (suja, gravada no disco)" : "");
        }

        f = &s->quadros[q];
        f->pagina = pagina;
        f->sujo = escrita;
        f->referenciado = 1;
        f->carga = s->tempo;
        f->ultimo_acesso = s->tempo;
        f->frequencia = 1;
        f->proximo_uso = s->prox_uso ? s->prox_uso[s->idx] : 0;

        tp_insere(s->tabela, pagina, q);
        s->alg->carregou(s, q);
    }

    s->idx++;
}

void sim_finalizar(Simulador *s)
{
    if (s->alg->finalizar)
        s->alg->finalizar(s);
    free(s->quadros);
    s->quadros = NULL;
}
