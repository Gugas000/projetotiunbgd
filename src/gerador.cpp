#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Uso: " << argv[0] << " <matricula1> <matricula2> [arquivo_saida] [seed]\n";
        return 1;
    }

    uint64_t mat1 = std::stoull(argv[1]);
    uint64_t mat2 = std::stoull(argv[2]);
    std::string out_path = (argc >= 4) ? argv[3] : "tests/sintetico.bin";
    uint64_t seed = (argc >= 5) ? std::stoull(argv[4]) : 20261128ULL;

    const uint64_t m = (mat1 + mat2) % 100ULL;
    const int k = static_cast<int>(4ULL + (m % 5ULL));
    const double r = 0.55 + 0.02 * static_cast<double>((m / 5ULL) % 10ULL);

    // Calcula p_i = r^i * (1 - r) / (1 - r^k) e entropia teorica H(X)
    std::vector<double> probs(static_cast<size_t>(k), 0.0);
    double denom = 1.0 - std::pow(r, k);
    double h_teorica = 0.0;

    for (int i = 0; i < k; ++i) {
        double p_i = (std::pow(r, i) * (1.0 - r)) / denom;
        probs[static_cast<size_t>(i)] = p_i;
        if (p_i > 0.0) {
            h_teorica -= p_i * std::log2(p_i);
        }
    }

    const uint64_t total_bytes = 5000000ULL;
    std::ofstream out(out_path, std::ios::binary);
    if (!out) {
        std::cerr << "Erro ao abrir arquivo de saida: " << out_path << "\n";
        return 1;
    }

    std::mt19937_64 rng(seed);
    std::discrete_distribution<int> dist(probs.begin(), probs.end());

    std::vector<uint64_t> counts(static_cast<size_t>(k), 0ULL);
    std::vector<char> buffer;
    buffer.reserve(65536);

    for (uint64_t n = 0; n < total_bytes; ++n) {
        int sym = dist(rng);
        counts[static_cast<size_t>(sym)]++;
        buffer.push_back(static_cast<char>(sym));
        if (buffer.size() == buffer.capacity()) {
            out.write(buffer.data(), static_cast<std::streamsize>(buffer.size()));
            buffer.clear();
        }
    }
    if (!buffer.empty()) {
        out.write(buffer.data(), static_cast<std::streamsize>(buffer.size()));
    }

    // Entropia empirica H_hat a partir das frequencias observadas no arquivo gerado
    double h_empirica = 0.0;
    const double n_d = static_cast<double>(total_bytes);
    for (int i = 0; i < k; ++i) {
        if (counts[static_cast<size_t>(i)] > 0ULL) {
            double p_hat = static_cast<double>(counts[static_cast<size_t>(i)]) / n_d;
            h_empirica -= p_hat * std::log2(p_hat);
        }
    }

    std::cout << std::fixed << std::setprecision(6);
    std::cout << "Arquivo gerado:      " << out_path << " (" << total_bytes << " bytes)\n";
    std::cout << "m = " << m << ", k = " << k << ", r = " << r << "\n";
    std::cout << "Entropia teorica H(X): " << h_teorica << " bits/simbolo\n";
    std::cout << "Entropia empirica H^:  " << h_empirica << " bits/simbolo\n";
    return 0;
}