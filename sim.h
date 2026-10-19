#ifndef SIM_H
#define SIM_H

#include "tabela.h"

#define NUNCA ((unsigned long)-1)

/* Estado de um quadro de memória física. Alguns campos só são usados
 * por algoritmos específicos (indicados nos comentários). */
typedef struct {
    unsigned pagina;
    int sujo;                   /* página foi escrita desde a carga */
    int referenciado;           /* bit R (CLOCK) */
    unsigned long carga;        /* instante em que a página foi carregada */
    unsigned long ultimo_acesso;
    unsigned long frequencia;   /* nº de acessos desde a carga (LFU) */
    unsigned long proximo_uso;  /* índice do próximo acesso à página (OPT) */
    int pos_heap;               /* posição no heap (LFU/OPT), -1 se fora */
    int ant, prox;              /* lista de recência (LRU) */
} Quadro;

typedef struct Simulador Simulador;

/* Interface comum dos algoritmos de substituição. */
typedef struct {
    const char *nome;
    int precisa_futuro;                     /* 1 se precisa do trace completo (OPT) */
    void (*iniciar)(Simulador *s);
    void (*acerto)(Simulador *s, int q);    /* página já estava no quadro q */
    void (*carregou)(Simulador *s, int q);  /* página nova acabou de entrar em q */
    int  (*vitima)(Simulador *s);           /* escolhe quadro a ser substituído */
    void (*finalizar)(Simulador *s);
} Algoritmo;

struct Simulador {
    Quadro *quadros;
    int nquadros;
    int ocupados;
    unsigned long tempo;            /* contador incrementado a cada acesso */
    unsigned long idx;              /* índice do acesso atual no trace */
    const Algoritmo *alg;
    TabelaPaginas *tabela;
    const unsigned long *prox_uso;  /* só para o OPT */
    void *estado;                   /* estado próprio do algoritmo */
    int debug;

    /* estatísticas */
    unsigned long acessos;
    unsigned long leituras;
    unsigned long escritas;
    unsigned long faltas;            /* páginas lidas do disco */
    unsigned long paginas_escritas;  /* páginas sujas gravadas no disco */
};

void sim_iniciar(Simulador *s, const Algoritmo *alg, TabelaPaginas *t,
                 int nquadros, const unsigned long *prox_uso, int debug);
void sim_acesso(Simulador *s, unsigned addr, unsigned pagina, int escrita);
void sim_finalizar(Simulador *s);

#endif
