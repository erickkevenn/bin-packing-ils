# Bin Packing — Meta-heurística ILS (C++)

Implementação de uma meta-heurística de solução única (**Iterated Local Search**) para o problema do **Bin Packing**, conforme especificado no trabalho.

---

## Compilar

Requisito: **GCC / MinGW** instalado e no PATH.

```bash
g++ -O2 -std=c++17 -o bin_packing bin_packing.cpp
```

---

## Executar

### Modo demo (100 itens aleatórios)
```powershell
.\bin_packing.exe --demo <tempo_limite_segundos>
```
Exemplo — 10 segundos:
```powershell
.\bin_packing.exe --demo 10
```

### Com arquivo de instância
```powershell
.\bin_packing.exe <arquivo> <tempo_limite_segundos>
```
Exemplo:
```powershell
.\bin_packing.exe instancia.txt 60
```

### Formato do arquivo de instância
```
10
0.5
0.3
0.8
0.4
0.2
0.6
0.7
0.1
0.9
0.35
```
Linha 1: número de itens `n`. Linhas seguintes: tamanho de cada item (valor entre 0 e 1).

---

## Descrição da solução

### (a) Representação
Cada solução mantém três vetores sincronizados:

| Vetor | Conteúdo |
|---|---|
| `bins[b]` | Índices dos itens no bin `b` |
| `load[b]` | Carga acumulada do bin `b` |
| `item_bin[i]` | Qual bin contém o item `i` |

### (b) Função de avaliação
Custo lexicográfico `(k, slack²)`:
- **k** — número de bins usados (minimizar)
- **slack²** — Σ (1 − carga_b)² — desempate, recompensa bins bem cheios

### (c) Busca local — First Improvement
Duas vizinhanças exploradas em sequência:
1. **Relocação** — move um item de um bin para outro; se o bin de origem esvazia, é removido (reduz k)
2. **Swap** — troca dois itens de bins distintos, desde que ambos permaneçam viáveis

Aceita o **primeiro movimento** que melhora `(k, slack²)` e reinicia a varredura.

### (d) Critério de parada
Tempo limite em segundos passado via linha de comando. Medido com `std::chrono::steady_clock`.

### Meta-heurística: ILS
```
1. Solução inicial via FFD (First Fit Decreasing)
2. Aplica busca local até estabilizar
3. Repete até o tempo acabar:
   a. Perturba: esvazia 2–10 bins e redistribui com Best-Fit Decreasing
   b. Aplica busca local (máx. 200 iterações)
   c. Aceita se melhorar (ou for levemente pior — diversificação)
   d. Se estagnado por 20 iterações: aumenta perturbação, reinicia do melhor
```

---

## Exemplo de saída (demo, 100 itens, 10 segundos)

```
Modo demo: gerando instância aleatória com 100 itens...
Itens (primeiros 10): [0.7372, 0.2467, 0.7238, 0.5775, 0.4567, 0.1800, 0.4674, 0.3670, 0.2143, 0.6207, ...]

[0.01s] Inicial (FFD+BL): 51 bins
[0.01s] Melhora: 51 bins  (iter 1)
[0.03s] Melhora: 51 bins  (iter 16)
...
[9.85s] Melhora: 51 bins  (iter 9906)

[10.00s] Total de iterações: 10060

==================================================
  SOLUÇÃO FINAL
==================================================
  Número de bins usados   : 51
  Custo secundário (slack²): 0.1189
  Viável                  : Sim
==================================================
  Bin   1 | carga=0.9253 | itens=[0.1373, 0.7880]
  Bin   2 | carga=0.9409 | itens=[0.6818, 0.2591]
  Bin   3 | carga=0.9417 | itens=[0.3208, 0.6209]
  Bin   4 | carga=0.9661 | itens=[0.1251, 0.8410]
  Bin   5 | carga=0.9916 | itens=[0.4060, 0.5856]
  Bin   6 | carga=0.9598 | itens=[0.1184, 0.8413]
  Bin   7 | carga=0.9501 | itens=[0.2458, 0.7043]
  Bin   8 | carga=0.9832 | itens=[0.5318, 0.4515]
  Bin   9 | carga=0.9636 | itens=[0.8508, 0.1128]
  Bin  10 | carga=0.9437 | itens=[0.2664, 0.6774]
  Bin  11 | carga=0.9547 | itens=[0.2862, 0.6685]
  Bin  12 | carga=0.9663 | itens=[0.8538, 0.1125]
  Bin  13 | carga=0.9390 | itens=[0.6776, 0.2614]
  Bin  14 | carga=0.9446 | itens=[0.2467, 0.6979]
  Bin  15 | carga=0.9643 | itens=[0.8320, 0.1323]
  Bin  16 | carga=0.9553 | itens=[0.7666, 0.1887]
  Bin  17 | carga=0.9278 | itens=[0.4674, 0.4604]
  Bin  18 | carga=0.9520 | itens=[0.7756, 0.1763]
  Bin  19 | carga=0.9644 | itens=[0.2322, 0.7321]
  Bin  20 | carga=0.9332 | itens=[0.4734, 0.4598]
  Bin  21 | carga=0.9624 | itens=[0.7238, 0.2387]
  Bin  22 | carga=0.9317 | itens=[0.5947, 0.3370]
  Bin  23 | carga=0.8938 | itens=[0.8938]
  Bin  24 | carga=0.9538 | itens=[0.2847, 0.6691]
  Bin  25 | carga=0.8866 | itens=[0.8866]
  Bin  26 | carga=0.9538 | itens=[0.1800, 0.7738]
  Bin  27 | carga=0.9525 | itens=[0.6327, 0.3198]
  Bin  28 | carga=0.9765 | itens=[0.4567, 0.5198]
  Bin  29 | carga=0.9802 | itens=[0.8689, 0.1113]
  Bin  30 | carga=0.9515 | itens=[0.7372, 0.2143]
  Bin  31 | carga=0.9354 | itens=[0.6466, 0.2888]
  Bin  32 | carga=0.9858 | itens=[0.5775, 0.4083]
  Bin  33 | carga=0.9911 | itens=[0.5848, 0.4063]
  Bin  34 | carga=0.9894 | itens=[0.5506, 0.4387]
  Bin  35 | carga=0.9830 | itens=[0.1057, 0.8774]
  Bin  36 | carga=0.9371 | itens=[0.6442, 0.2928]
  Bin  37 | carga=0.9399 | itens=[0.6351, 0.3049]
  Bin  38 | carga=0.9563 | itens=[0.3670, 0.5893]
  Bin  39 | carga=0.9891 | itens=[0.4401, 0.5490]
  Bin  40 | carga=0.9853 | itens=[0.5694, 0.4159]
  Bin  41 | carga=0.9762 | itens=[0.5167, 0.4596]
  Bin  42 | carga=0.9796 | itens=[0.1006, 0.8790]
  Bin  43 | carga=0.9828 | itens=[0.1106, 0.8722]
  Bin  44 | carga=0.9516 | itens=[0.1725, 0.7791]
  Bin  45 | carga=0.9252 | itens=[0.1451, 0.7800]
  Bin  46 | carga=0.9847 | itens=[0.5880, 0.3967]
  Bin  47 | carga=0.9552 | itens=[0.5940, 0.3612]
  Bin  48 | carga=0.9555 | itens=[0.6207, 0.3348]
  Bin  49 | carga=0.9740 | itens=[0.4199, 0.5542]
  Bin  50 | carga=0.9725 | itens=[0.4161, 0.5564]
  Bin  51 | carga=0.9859 | itens=[0.4128, 0.5730]
```

> **Observação sobre o encoding:** se o terminal mostrar caracteres estranhos nos acentos (ex: `├│`), execute `chcp 65001` no PowerShell antes de rodar o programa para ativar UTF-8.
