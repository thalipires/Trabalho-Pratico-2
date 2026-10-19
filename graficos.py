#!/usr/bin/env python3
"""Gera os gráficos a partir de resultados.csv (saída de experimentos.sh).

Uso: python3 graficos.py [resultados.csv]
Cria a pasta graficos/ com um PNG por experimento.
"""
import csv
import os
import sys
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

arquivo = sys.argv[1] if len(sys.argv) > 1 else "resultados.csv"
os.makedirs("graficos", exist_ok=True)

with open(arquivo) as f:
    linhas = list(csv.DictReader(f))

programas = sorted({l["arquivo"] for l in linhas})
nome = lambda caminho: os.path.basename(caminho).replace(".log", "")


def grade(titulo, n):
    cols = min(n, 2)
    rows = (n + cols - 1) // cols
    fig, eixos = plt.subplots(rows, cols, figsize=(6 * cols, 4 * rows), squeeze=False)
    fig.suptitle(titulo)
    return fig, [e for linha in eixos for e in linha]


def salvar(fig, eixos, n, nome_arq):
    for e in eixos[n:]:
        e.set_visible(False)
    fig.tight_layout()
    fig.savefig(os.path.join("graficos", nome_arq), dpi=120)
    plt.close(fig)
    print("graficos/" + nome_arq)


def por_algoritmo(experimento, eixo_x, metrica, titulo, rotulo_y, nome_arq):
    fig, eixos = grade(titulo, len(programas))
    for ax, prog in zip(eixos, programas):
        series = defaultdict(list)
        for l in linhas:
            if l["experimento"] == experimento and l["arquivo"] == prog:
                series[l["algoritmo"]].append((int(l[eixo_x]), float(l[metrica])))
        for alg, pts in sorted(series.items()):
            pts.sort()
            ax.plot([p[0] for p in pts], [p[1] for p in pts], marker="o", label=alg)
        ax.set_title(nome(prog))
        ax.set_xscale("log", base=2)
        ax.set_xlabel(eixo_x.replace("_kb", " (KB)"))
        ax.set_ylabel(rotulo_y)
        ax.grid(alpha=0.3)
        ax.legend(fontsize=8)
    salvar(fig, eixos, len(programas), nome_arq)


def por_tabela(metrica, titulo, rotulo_y, nome_arq, log_y=False):
    fig, eixos = grade(titulo, len(programas))
    for ax, prog in zip(eixos, programas):
        series = defaultdict(list)
        for l in linhas:
            if l["experimento"] == "tabela" and l["arquivo"] == prog:
                series[l["tabela"]].append((int(l["pagina_kb"]), float(l[metrica])))
        for tab, pts in sorted(series.items()):
            pts.sort()
            ax.plot([p[0] for p in pts], [p[1] for p in pts], marker="o", label=tab)
        ax.set_title(nome(prog))
        ax.set_xscale("log", base=2)
        if log_y:
            ax.set_yscale("log")
        ax.set_xlabel("pagina (KB)")
        ax.set_ylabel(rotulo_y)
        ax.grid(alpha=0.3)
        ax.legend(fontsize=8)
    salvar(fig, eixos, len(programas), nome_arq)


por_algoritmo("memoria", "memoria_kb", "taxa_faltas",
              "Taxa de faltas x tamanho da memória (páginas de 4 KB)",
              "taxa de faltas", "faltas_memoria.png")
por_algoritmo("memoria", "memoria_kb", "paginas_escritas",
              "Páginas escritas x tamanho da memória (páginas de 4 KB)",
              "páginas escritas", "escritas_memoria.png")
por_algoritmo("pagina", "pagina_kb", "taxa_faltas",
              "Taxa de faltas x tamanho da página (memória fixa)",
              "taxa de faltas", "faltas_pagina.png")
por_tabela("bytes_tabela", "Memória ocupada pela tabela de páginas",
           "bytes", "tabela_memoria.png", log_y=True)
por_tabela("ns_por_consulta", "Tempo médio por consulta",
           "ns / consulta", "tabela_tempo.png")
por_tabela("entradas_por_consulta", "Entradas lidas por consulta",
           "entradas", "tabela_entradas.png")
