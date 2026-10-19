#ifndef TABELA_H
#define TABELA_H

#include <stddef.h>

/* Tipos de tabela de páginas suportados. */
typedef enum {
    TP_DENSA,
    TP_2NIVEIS,
    TP_3NIVEIS,
    TP_INVERTIDA
} TipoTabela;

/* Entrada da tabela invertida: uma por quadro físico.
 * O número do quadro é o próprio índice da entrada. */
typedef struct {
    unsigned pagina;
    int prox;               /* próximo quadro na mesma cadeia do hash */
} EntradaInvertida;

typedef struct {
    TipoTabela tipo;
    unsigned bits_pagina;   /* bits do número de página (32 - s) */

    /* densa: vetor com uma entrada por página virtual */
    int *densa;

    /* hierárquica: bits[0] indexa o nível mais alto */
    int niveis;
    unsigned bits[3];
    unsigned desloc[3];
    void *raiz;

    /* invertida: tabela de âncoras (hash) + vetor indexado por quadro */
    int nquadros;
    EntradaInvertida *inv;
    int *ancora;
    unsigned bits_hash;

    /* estatísticas */
    unsigned long consultas;
    unsigned long acessos_memoria; /* leituras de entradas durante consultas */
    size_t bytes;                  /* memória ocupada pela estrutura */
    unsigned long tabelas;         /* nº de tabelas/vetores alocados */
} TabelaPaginas;

TabelaPaginas *tp_criar(TipoTabela tipo, unsigned bits_pagina, int nquadros);
void tp_destruir(TabelaPaginas *t);

/* Retorna o quadro onde a página está, ou -1 se não estiver mapeada. */
int  tp_busca(TabelaPaginas *t, unsigned pagina);
void tp_insere(TabelaPaginas *t, unsigned pagina, int quadro);
void tp_remove(TabelaPaginas *t, unsigned pagina);

/* Mede o tempo médio (ns) de uma consulta, repetindo as buscas do trace
 * com a tabela no estado final. Não altera as estatísticas. */
double tp_medir_consulta(TabelaPaginas *t, const unsigned *paginas, unsigned long n);

const char *tp_nome(TipoTabela tipo);
int tp_tipo_por_nome(const char *nome, TipoTabela *tipo);

#endif
