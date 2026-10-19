#ifndef ALGORITMOS_H
#define ALGORITMOS_H

#include <stdio.h>
#include "sim.h"

/* Retorna o algoritmo com o nome dado, ou NULL se não existir. */
const Algoritmo *algoritmo_por_nome(const char *nome);

/* Lista os nomes disponíveis (para a mensagem de uso). */
void algoritmos_listar(FILE *saida);

#endif
