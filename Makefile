CC      = gcc
CFLAGS  = -std=c99 -D_DEFAULT_SOURCE -Wall -Wextra -O2

OBJS = main.o sim.o algoritmos.o tabela.o

all: simulador gerador

simulador: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

gerador: gerador.c
	$(CC) $(CFLAGS) -o $@ gerador.c

main.o: main.c sim.h tabela.h algoritmos.h
sim.o: sim.c sim.h tabela.h
algoritmos.o: algoritmos.c algoritmos.h sim.h tabela.h
tabela.o: tabela.c tabela.h

# Sequência de referência clássica (Silberschatz) com 3 quadros:
# FIFO = 15 faltas, LRU = 12, OPT = 9. Testa também os 4 tipos de tabela.
teste: simulador
	@ok=1; \
	for t in densa 2niveis 3niveis invertida; do \
	  for par in fifo:15 lru:12 opt:9; do \
	    alg=$${par%%:*}; esp=$${par##*:}; \
	    obt=$$(./simulador $$alg testes/livro.log 4 12 -t $$t | awk -F': ' '/Páginas lidas/{print $$2}'); \
	    if [ "$$obt" = "$$esp" ]; then echo "ok    $$alg/$$t: $$obt faltas"; \
	    else echo "FALHA $$alg/$$t: $$obt faltas (esperado $$esp)"; ok=0; fi; \
	  done; \
	done; [ $$ok = 1 ]

# Gera os arquivos de teste sintéticos em testes/
traces: gerador
	for p in sequencial aleatorio localidade laco zipf; do \
	  ./gerador $$p 1000000 > testes/$$p.log; \
	done

clean:
	rm -f *.o simulador gerador

.PHONY: all teste traces clean
