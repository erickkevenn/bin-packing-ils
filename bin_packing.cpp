/*
 * Bin Packing — Meta-heurística de Solução Única (ILS)
 * =====================================================
 * Compilar:
 *   g++ -O2 -std=c++17 -o bin_packing bin_packing.cpp
 *
 * Uso:
 *   ./bin_packing <arquivo_instancia> <tempo_limite_segundos>
 *   ./bin_packing --demo               <tempo_limite_segundos>
 *
 * Formato do arquivo de instância:
 *   Linha 1 : n   (número de itens)
 *   Linhas 2..n+1: tamanho de cada item (double entre 0 e 1)
 */

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

// ============================================================
// Utilitários de tempo
// ============================================================
using Clock     = std::chrono::steady_clock;
using TimePoint = std::chrono::time_point<Clock>;

static inline double elapsed(const TimePoint &start) {
    return std::chrono::duration<double>(Clock::now() - start).count();
}

// ============================================================
// Gerador aleatório global
// ============================================================
static std::mt19937 rng(42);

// ============================================================
// (a) REPRESENTAÇÃO DA SOLUÇÃO
// ============================================================
//
// bins[b]    : vetor de índices de itens no bin b
// load[b]    : carga acumulada do bin b  (atualizada incrementalmente)
// item_bin[i]: índice do bin que contém o item i  (-1 = sem bin)
//
// Invariante: item_bin[i] == b  <=>  bins[b] contém i
// ============================================================

static constexpr double EPS = 1e-9;

struct Solution {
    std::vector<double> items;  // referência ao vetor global de tamanhos
    int n;

    std::vector<std::vector<int>> bins;
    std::vector<double>           load;
    std::vector<int>              item_bin;

    explicit Solution(const std::vector<double> &items_)
        : items(items_), n(static_cast<int>(items_.size())),
          item_bin(items_.size(), -1) {}

    // copia profunda
    Solution clone() const {
        Solution s(items);
        s.bins     = bins;
        s.load     = load;
        s.item_bin = item_bin;
        return s;
    }

    // abre um novo bin vazio e retorna seu índice
    int add_bin() {
        bins.emplace_back();
        load.push_back(0.0);
        return static_cast<int>(bins.size()) - 1;
    }

    // move item para dest_bin (que já deve existir)
    void move_item(int item, int dest) {
        int src = item_bin[item];
        if (src == dest) return;
        // remove da origem
        auto &bsrc = bins[src];
        bsrc.erase(std::find(bsrc.begin(), bsrc.end(), item));
        load[src] -= items[item];
        // insere no destino
        bins[dest].push_back(item);
        load[dest] += items[item];
        item_bin[item] = dest;
    }

    // remove bins vazios e reindexar tudo
    void remove_empty_bins() {
        std::unordered_map<int,int> remap;
        std::vector<std::vector<int>> new_bins;
        std::vector<double>           new_load;
        remap.reserve(bins.size());
        for (int old = 0; old < (int)bins.size(); ++old) {
            if (!bins[old].empty()) {
                remap[old] = static_cast<int>(new_bins.size());
                new_bins.push_back(std::move(bins[old]));
                new_load.push_back(load[old]);
            }
        }
        bins = std::move(new_bins);
        load = std::move(new_load);
        for (int i = 0; i < n; ++i)
            if (item_bin[i] != -1)
                item_bin[i] = remap.at(item_bin[i]);
    }

    int num_bins() const {
        int k = 0;
        for (auto &b : bins) k += !b.empty();
        return k;
    }

    bool is_feasible() const {
        for (double l : load)
            if (l > 1.0 + EPS) return false;
        return true;
    }
};

// ============================================================
// (b) FUNÇÃO DE AVALIAÇÃO
// ============================================================
// Custo primário  : número de bins usados       (minimizar)
// Custo secundário: Σ (1 - carga_b)²            (desempate)
// A comparação lexicográfica (k, slack²) guia a busca.

struct Eval {
    int    k;
    double slack_sq;

    bool operator<(const Eval &o) const {
        if (k != o.k)             return k < o.k;
        return slack_sq < o.slack_sq;
    }
    bool operator==(const Eval &o) const {
        return k == o.k && std::fabs(slack_sq - o.slack_sq) < 1e-12;
    }
    bool operator<=(const Eval &o) const { return !(o < *this); }
};

static Eval evaluate(const Solution &sol) {
    int    k = 0;
    double s = 0.0;
    for (int b = 0; b < (int)sol.bins.size(); ++b) {
        if (!sol.bins[b].empty()) {
            ++k;
            double slack = 1.0 - sol.load[b];
            s += slack * slack;
        }
    }
    return {k, s};
}

// ============================================================
// CONSTRUÇÃO — First Fit Decreasing (FFD)
// ============================================================

static Solution construct_ffd(const std::vector<double> &items) {
    int n = static_cast<int>(items.size());
    std::vector<int> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(),
              [&](int a, int b){ return items[a] > items[b]; });

    Solution sol(items);
    for (int idx : order) {
        double si = items[idx];
        bool placed = false;
        for (int b = 0; b < (int)sol.bins.size(); ++b) {
            if (sol.load[b] + si <= 1.0 + EPS) {
                sol.bins[b].push_back(idx);
                sol.load[b] += si;
                sol.item_bin[idx] = b;
                placed = true;
                break;
            }
        }
        if (!placed) {
            int b = sol.add_bin();
            sol.bins[b].push_back(idx);
            sol.load[b] += si;
            sol.item_bin[idx] = b;
        }
    }
    return sol;
}

// ============================================================
// (c) BUSCA LOCAL — First Improvement
//     Vizinhança 1: Relocação de um item entre bins
//     Vizinhança 2: Swap de dois itens de bins distintos
// ============================================================

static Solution local_search(Solution sol, int max_iter = -1) {
    bool improved = true;
    int  iters    = 0;
    Eval best     = evaluate(sol);

    // vetores auxiliares reusáveis
    std::vector<int> active, items_src, items_b;

    while (improved) {
        if (max_iter > 0 && iters >= max_iter) break;
        improved = false;
        ++iters;

        // lista de bins não-vazios
        active.clear();
        for (int b = 0; b < (int)sol.bins.size(); ++b)
            if (!sol.bins[b].empty()) active.push_back(b);

        // --- RELOCAÇÃO ---
        std::shuffle(active.begin(), active.end(), rng);

        for (int src : active) {
            if (sol.bins[src].empty()) continue;

            items_src = sol.bins[src];
            std::shuffle(items_src.begin(), items_src.end(), rng);

            for (int i : items_src) {
                double si = sol.items[i];
                for (int dst : active) {
                    if (dst == src) continue;
                    if (sol.load[dst] + si <= 1.0 + EPS) {
                        sol.move_item(i, dst);
                        bool src_empty = sol.bins[src].empty();
                        if (src_empty) sol.remove_empty_bins();

                        Eval ne = evaluate(sol);
                        if (ne < best) {
                            best     = ne;
                            improved = true;
                            goto next_reloc_iter;   // first improvement
                        }
                        // desfaz
                        // após remove_empty_bins o índice src pode ter mudado
                        if (src_empty) {
                            // src foi removido; i está em dst; src não existe mais.
                            // recalcula active e reinicia (raro)
                            improved = false;
                            goto next_reloc_iter;
                        }
                        sol.move_item(i, src);
                    }
                }
            }
        }
        next_reloc_iter:;

        if (improved) continue;

        // --- SWAP ---
        for (int ia = 0; ia < (int)active.size() && !improved; ++ia) {
            int a = active[ia];
            if (sol.bins[a].empty()) continue;

            items_src = sol.bins[a];
            std::shuffle(items_src.begin(), items_src.end(), rng);

            for (int i : items_src) {
                if (improved) break;
                double si = sol.items[i];

                for (int ib = ia + 1; ib < (int)active.size() && !improved; ++ib) {
                    int b2 = active[ib];
                    if (sol.bins[b2].empty()) continue;

                    items_b = sol.bins[b2];
                    std::shuffle(items_b.begin(), items_b.end(), rng);

                    for (int j : items_b) {
                        double sj = sol.items[j];
                        double new_load_a = sol.load[a]  - si + sj;
                        double new_load_b = sol.load[b2] - sj + si;
                        if (new_load_a <= 1.0 + EPS && new_load_b <= 1.0 + EPS) {
                            sol.move_item(i, b2);
                            sol.move_item(j, a);
                            Eval ne = evaluate(sol);
                            if (ne < best) {
                                best     = ne;
                                improved = true;
                                break;  // first improvement
                            }
                            // desfaz
                            sol.move_item(i, a);
                            sol.move_item(j, b2);
                        }
                    }
                }
            }
        }
    }
    return sol;
}

// ============================================================
// PERTURBAÇÃO (ILS)
// Esvazia `strength` bins aleatórios e redistribui seus
// itens usando Best-Fit Decreasing.
// ============================================================

static Solution perturb(const Solution &sol_in, int strength) {
    Solution sol = sol_in.clone();

    // lista de bins ativos
    std::vector<int> active;
    for (int b = 0; b < (int)sol.bins.size(); ++b)
        if (!sol.bins[b].empty()) active.push_back(b);

    if ((int)active.size() <= 1) return sol;

    int n_eject = std::min(strength, (int)active.size() - 1);

    // embaralha e pega os primeiros n_eject
    std::shuffle(active.begin(), active.end(), rng);
    active.resize(n_eject);

    // coleta itens a ejetar
    std::vector<int> ejected;
    for (int b : active)
        for (int item : sol.bins[b])
            ejected.push_back(item);

    // remove dos bins
    for (int item : ejected) {
        int b = sol.item_bin[item];
        auto &bv = sol.bins[b];
        bv.erase(std::find(bv.begin(), bv.end(), item));
        sol.load[b] -= sol.items[item];
        sol.item_bin[item] = -1;
    }
    sol.remove_empty_bins();

    // ordena decrescente por tamanho
    std::sort(ejected.begin(), ejected.end(),
              [&](int a, int b){ return sol.items[a] > sol.items[b]; });

    // reinsere: Best-Fit (bin com maior carga que ainda cabe)
    for (int item : ejected) {
        double si = sol.items[item];
        int best_b = -1;
        double best_load = -1.0;
        for (int b = 0; b < (int)sol.bins.size(); ++b) {
            if (sol.bins[b].empty()) continue;
            if (sol.load[b] + si <= 1.0 + EPS && sol.load[b] > best_load) {
                best_load = sol.load[b];
                best_b    = b;
            }
        }
        if (best_b == -1) {
            best_b = sol.add_bin();
        }
        sol.bins[best_b].push_back(item);
        sol.load[best_b] += si;
        sol.item_bin[item] = best_b;
    }
    return sol;
}

// ============================================================
// (d) CRITÉRIO DE PARADA — ILS com tempo limite via argv
// ============================================================

static Solution ils(const std::vector<double> &items,
                    double time_limit,
                    bool   verbose = true)
{
    TimePoint start = Clock::now();

    // 1. Solução inicial
    Solution current = construct_ffd(items);
    current = local_search(std::move(current));
    Solution best = current.clone();
    Eval best_eval = evaluate(best);

    if (verbose)
        std::cout << std::fixed << std::setprecision(2)
                  << "[" << elapsed(start) << "s] Inicial (FFD+BL): "
                  << best_eval.k << " bins\n";

    int iteration  = 0;
    int no_improve = 0;
    int strength   = 3;

    // loop principal — para quando o tempo se esgota
    while (elapsed(start) < time_limit) {
        ++iteration;

        Solution candidate = perturb(current, strength);
        candidate = local_search(std::move(candidate), 200);

        Eval ce = evaluate(candidate);

        if (ce < best_eval) {
            best       = candidate.clone();
            best_eval  = ce;
            current    = std::move(candidate);
            no_improve = 0;
            strength   = std::max(2, strength - 1);
            if (verbose)
                std::cout << std::fixed << std::setprecision(2)
                          << "[" << elapsed(start) << "s] Melhora: "
                          << best_eval.k << " bins  (iter " << iteration << ")\n";
        } else if (ce.k == best_eval.k && ce.slack_sq <= best_eval.slack_sq + 0.05) {
            // aceita solução levemente pior (diversificação)
            current = std::move(candidate);
            ++no_improve;
        } else {
            ++no_improve;
        }

        // perturbação adaptativa
        if (no_improve >= 20) {
            strength   = std::min(std::max(3, (int)best.bins.size() / 3), 10);
            current    = best.clone();
            no_improve = 0;
        }
    }

    if (verbose)
        std::cout << std::fixed << std::setprecision(2)
                  << "\n[" << elapsed(start) << "s] Total de iterações: "
                  << iteration << "\n";

    best.remove_empty_bins();
    return best;
}

// ============================================================
// Leitura de instância / geração demo
// ============================================================

static std::vector<double> read_instance(const std::string &path) {
    std::ifstream fin(path);
    if (!fin) {
        std::cerr << "Erro: não foi possível abrir o arquivo '" << path << "'\n";
        std::exit(1);
    }
    int n; fin >> n;
    std::vector<double> items(n);
    for (int i = 0; i < n; ++i) fin >> items[i];
    return items;
}

static std::vector<double> generate_demo(int n, unsigned seed = 42) {
    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> dist(0.1, 0.9);
    std::vector<double> items(n);
    for (auto &v : items) v = dist(gen);
    return items;
}

// ============================================================
// Impressão da solução
// ============================================================

static void print_solution(const Solution &sol) {
    Eval ev = evaluate(sol);
    std::string sep(50, '=');
    std::cout << "\n" << sep << "\n"
              << "  SOLUÇÃO FINAL\n"
              << sep << "\n"
              << "  Número de bins usados   : " << ev.k << "\n"
              << std::fixed << std::setprecision(4)
              << "  Custo secundário (slack²): " << ev.slack_sq << "\n"
              << "  Viável                  : " << (sol.is_feasible() ? "Sim" : "NÃO") << "\n"
              << sep << "\n";

    for (int b = 0; b < (int)sol.bins.size(); ++b) {
        if (sol.bins[b].empty()) continue;
        std::vector<int> sorted_items = sol.bins[b];
        std::sort(sorted_items.begin(), sorted_items.end());
        std::cout << "  Bin " << std::setw(3) << (b+1)
                  << " | carga=" << std::fixed << std::setprecision(4) << sol.load[b]
                  << " | itens=[";
        for (int idx = 0; idx < (int)sorted_items.size(); ++idx) {
            if (idx) std::cout << ", ";
            std::cout << std::fixed << std::setprecision(4)
                      << sol.items[sorted_items[idx]];
        }
        std::cout << "]\n";
    }
}

// ============================================================
// main
// ============================================================

int main(int argc, char *argv[]) {
    if (argc < 3) {
        std::cerr
            << "Uso: " << argv[0] << " <arquivo_instancia|--demo> <tempo_limite_segundos>\n"
            << "Exemplos:\n"
            << "  " << argv[0] << " instancia.txt 60\n"
            << "  " << argv[0] << " --demo 10\n";
        return 1;
    }

    std::string arg1(argv[1]);
    double time_limit = std::stod(argv[2]);

    std::vector<double> items;
    if (arg1 == "--demo") {
        int n = 100;
        std::cout << "Modo demo: gerando instância aleatória com " << n << " itens...\n";
        items = generate_demo(n);
    } else {
        items = read_instance(arg1);
        std::cout << "Instância: " << arg1
                  << "  |  " << items.size() << " itens"
                  << "  |  Tempo limite: " << time_limit << "s\n";
    }

    int n = static_cast<int>(items.size());
    std::cout << "Itens (primeiros 10): [";
    for (int i = 0; i < std::min(n, 10); ++i) {
        if (i) std::cout << ", ";
        std::cout << std::fixed << std::setprecision(4) << items[i];
    }
    if (n > 10) std::cout << ", ...";
    std::cout << "]\n\n";

    Solution best = ils(items, time_limit, /*verbose=*/true);
    print_solution(best);
    return 0;
}
