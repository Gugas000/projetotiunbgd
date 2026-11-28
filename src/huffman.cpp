#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <queue>
#include <string>
#include <vector>

namespace {

constexpr char kMagic[4] = {'H', 'U', 'F', 'F'};

struct Node {
    uint64_t freq = 0;
    uint8_t symbol = 0;
    bool is_leaf = false;
    int left = -1;
    int right = -1;
};

struct HeapItem {
    uint64_t freq;
    int node_idx;
    bool operator>(const HeapItem& other) const {
        if (freq != other.freq) return freq > other.freq;
        return node_idx > other.node_idx;
    }
};

struct Code {
    uint64_t bits = 0; // MSB-first dentro dos 'length' bits menos significativos
    int length = 0;
};

class BitWriter {
public:
    explicit BitWriter(std::ostream& out) : out_(out) {}

    void write_bit(int bit) {
        buf_ = static_cast<uint8_t>((buf_ << 1) | (bit & 1));
        bit_count_++;
        if (bit_count_ == 8) {
            flush_byte();
        }
    }

    void write_code(const Code& c) {
        for (int i = c.length - 1; i >= 0; --i) {
            int bit = static_cast<int>((c.bits >> i) & 1ULL);
            write_bit(bit);
        }
    }

    // Zero-padding ao final para completar o último byte
    void flush_zero_padded() {
        if (bit_count_ > 0) {
            buf_ = static_cast<uint8_t>(buf_ << (8 - bit_count_));
            out_.write(reinterpret_cast<const char*>(&buf_), 1);
            buf_ = 0;
            bit_count_ = 0;
        }
    }

private:
    void flush_byte() {
        out_.write(reinterpret_cast<const char*>(&buf_), 1);
        buf_ = 0;
        bit_count_ = 0;
    }

    std::ostream& out_;
    uint8_t buf_ = 0;
    int bit_count_ = 0;
};

class BitReader {
public:
    explicit BitReader(std::istream& in) : in_(in) {}

    int read_bit() {
        if (bit_pos_ == 0) {
            char c = 0;
            if (!in_.get(c)) {
                return -1;
            }
            buf_ = static_cast<uint8_t>(c);
            bit_pos_ = 8;
        }
        bit_pos_--;
        return static_cast<int>((buf_ >> bit_pos_) & 1U);
    }

private:
    std::istream& in_;
    uint8_t buf_ = 0;
    int bit_pos_ = 0;
};

// Constrói a árvore de Huffman; retorna o índice da raiz, ou -1 se não houver símbolos
int build_huffman_tree(const std::array<uint64_t, 256>& freqs, std::vector<Node>& tree) {
    tree.clear();
    std::priority_queue<HeapItem, std::vector<HeapItem>, std::greater<HeapItem>> pq;

    for (int sym = 0; sym < 256; ++sym) {
        if (freqs[sym] > 0) {
            Node n;
            n.freq = freqs[sym];
            n.symbol = static_cast<uint8_t>(sym);
            n.is_leaf = true;
            int idx = static_cast<int>(tree.size());
            tree.push_back(n);
            pq.push({n.freq, idx});
        }
    }

    if (pq.empty()) {
        return -1;
    }

    // Caso degenerado: apenas 1 símbolo distinto no arquivo
    // Criamos um nó pai artificial para que o símbolo tenha código explícito de 1 bit ('0')
    if (pq.size() == 1) {
        int only_idx = pq.top().node_idx;
        pq.pop();
        Node parent;
        parent.freq = tree[only_idx].freq;
        parent.is_leaf = false;
        parent.left = only_idx;
        parent.right = -1;
        int root = static_cast<int>(tree.size());
        tree.push_back(parent);
        return root;
    }

    while (pq.size() > 1) {
        HeapItem a = pq.top();
        pq.pop();
        HeapItem b = pq.top();
        pq.pop();

        Node parent;
        parent.freq = a.freq + b.freq;
        parent.is_leaf = false;
        parent.left = a.node_idx;
        parent.right = b.node_idx;

        int parent_idx = static_cast<int>(tree.size());
        tree.push_back(parent);
        pq.push({parent.freq, parent_idx});
    }

    return pq.top().node_idx;
}

void generate_codes(const std::vector<Node>& tree, int node_idx, uint64_t prefix, int depth,
                    std::array<Code, 256>& codes) {
    if (node_idx < 0) return;
    const Node& n = tree[node_idx];
    if (n.is_leaf) {
        // Se for raiz única por algum motivo, garante ao menos 1 bit
        codes[n.symbol] = {prefix, (depth > 0 ? depth : 1)};
        return;
    }
    if (n.left >= 0) {
        generate_codes(tree, n.left, (prefix << 1), depth + 1, codes);
    }
    if (n.right >= 0) {
        generate_codes(tree, n.right, (prefix << 1) | 1ULL, depth + 1, codes);
    }
}

void write_header(std::ostream& out, uint64_t original_size,
                  const std::array<uint64_t, 256>& freqs) {
    out.write(kMagic, sizeof(kMagic));
    out.write(reinterpret_cast<const char*>(&original_size), sizeof(original_size));

    uint16_t distinct = 0;
    for (uint64_t f : freqs) {
        if (f > 0) distinct++;
    }
    out.write(reinterpret_cast<const char*>(&distinct), sizeof(distinct));

    for (uint32_t sym = 0; sym < 256; ++sym) {
        if (freqs[sym] > 0) {
            uint8_t s = static_cast<uint8_t>(sym);
            uint64_t f = freqs[sym];
            out.write(reinterpret_cast<const char*>(&s), sizeof(s));
            out.write(reinterpret_cast<const char*>(&f), sizeof(f));
        }
    }
}

bool read_header(std::istream& in, uint64_t& original_size,
                 std::array<uint64_t, 256>& freqs) {
    char magic[4] = {0};
    if (!in.read(magic, sizeof(magic))) return false;
    for (int i = 0; i < 4; ++i) {
        if (magic[i] != kMagic[i]) return false;
    }

    if (!in.read(reinterpret_cast<char*>(&original_size), sizeof(original_size))) return false;

    uint16_t distinct = 0;
    if (!in.read(reinterpret_cast<char*>(&distinct), sizeof(distinct))) return false;
    if (distinct > 256) return false;

    freqs.fill(0);
    for (uint16_t i = 0; i < distinct; ++i) {
        uint8_t sym = 0;
        uint64_t f = 0;
        if (!in.read(reinterpret_cast<char*>(&sym), sizeof(sym))) return false;
        if (!in.read(reinterpret_cast<char*>(&f), sizeof(f))) return false;
        freqs[sym] = f;
    }
    return true;
}

std::string default_compressed_name(const std::string& input_path) {
    return input_path + ".huff";
}

std::string default_decompressed_name(const std::string& input_path) {
    const std::string suffix = ".huff";
    if (input_path.size() > suffix.size() &&
        input_path.compare(input_path.size() - suffix.size(), suffix.size(), suffix) == 0) {
        return input_path.substr(0, input_path.size() - suffix.size()) + ".dec";
    }
    return input_path + ".dec";
}

bool compress_file(const std::string& input_path) {
    std::ifstream in(input_path, std::ios::binary);
    if (!in) {
        std::cerr << "Erro ao abrir arquivo de entrada: " << input_path << "\n";
        return false;
    }

    std::array<uint64_t, 256> freqs{};
    uint64_t total_bytes = 0;
    char ch = 0;
    while (in.get(ch)) {
        uint8_t sym = static_cast<uint8_t>(ch);
        freqs[sym]++;
        total_bytes++;
    }

    std::string out_path = default_compressed_name(input_path);
    std::ofstream out(out_path, std::ios::binary);
    if (!out) {
        std::cerr << "Erro ao criar arquivo compactado: " << out_path << "\n";
        return false;
    }

    write_header(out, total_bytes, freqs);

    std::vector<Node> tree;
    int root = build_huffman_tree(freqs, tree);
    std::array<Code, 256> codes{};
    if (root >= 0) {
        generate_codes(tree, root, 0ULL, 0, codes);
    }

    // Segunda passada para codificar bit a bit
    in.clear();
    in.seekg(0, std::ios::beg);

    BitWriter writer(out);
    while (in.get(ch)) {
        uint8_t sym = static_cast<uint8_t>(ch);
        writer.write_code(codes[sym]);
    }
    writer.flush_zero_padded();
    out.flush();

    // Cálculo de H_hat (bits/símbolo) e L (bits/símbolo)
    double h_hat = 0.0;
    double l_avg = 0.0;
    if (total_bytes > 0) {
        const double n_d = static_cast<double>(total_bytes);
        for (int sym = 0; sym < 256; ++sym) {
            if (freqs[sym] > 0) {
                double p = static_cast<double>(freqs[sym]) / n_d;
                h_hat -= p * std::log2(p);
                l_avg += p * static_cast<double>(codes[sym].length);
            }
        }
    }

    // Obtém tamanho final do arquivo compactado
    out.close();
    std::ifstream check_out(out_path, std::ios::binary | std::ios::ate);
    uint64_t comp_bytes = check_out ? static_cast<uint64_t>(check_out.tellg()) : 0;

    double ratio = (comp_bytes > 0)
        ? (static_cast<double>(total_bytes) / static_cast<double>(comp_bytes))
        : 0.0;

    std::cout << std::fixed << std::setprecision(6);
    std::cout << "Arquivo original:    " << total_bytes << " bytes\n";
    std::cout << "Arquivo compactado:  " << comp_bytes << " bytes (" << out_path << ")\n";
    std::cout << "Entropia estimada H: " << h_hat << " bits/simbolo\n";
    std::cout << "Comp. medio L:       " << l_avg << " bits/simbolo\n";
    std::cout << "Taxa de compressao:  " << ratio << "\n";
    return true;
}

bool decompress_file(const std::string& input_path) {
    std::ifstream in(input_path, std::ios::binary);
    if (!in) {
        std::cerr << "Erro ao abrir arquivo compactado: " << input_path << "\n";
        return false;
    }

    uint64_t original_size = 0;
    std::array<uint64_t, 256> freqs{};
    if (!read_header(in, original_size, freqs)) {
        std::cerr << "Cabecalho invalido ou corrompido.\n";
        return false;
    }

    std::string out_path = default_decompressed_name(input_path);
    std::ofstream out(out_path, std::ios::binary);
    if (!out) {
        std::cerr << "Erro ao criar arquivo decodificado: " << out_path << "\n";
        return false;
    }

    if (original_size == 0) {
        return true;
    }

    std::vector<Node> tree;
    int root = build_huffman_tree(freqs, tree);
    if (root < 0) {
        std::cerr << "Arvore de Huffman vazia para arquivo nao vazio.\n";
        return false;
    }

    BitReader reader(in);
    uint64_t decoded = 0;
    while (decoded < original_size) {
        int curr = root;
        while (!tree[curr].is_leaf) {
            int bit = reader.read_bit();
            if (bit < 0) {
                std::cerr << "Fim inesperado do fluxo de bits durante a decodificacao.\n";
                return false;
            }
            int next = (bit == 0) ? tree[curr].left : tree[curr].right;
            if (next < 0) {
                std::cerr << "Caminho invalido na arvore de Huffman.\n";
                return false;
            }
            curr = next;
        }
        char sym = static_cast<char>(tree[curr].symbol);
        out.write(&sym, 1);
        decoded++;
    }

    return true;
}

void print_usage(const char* prog_name) {
    std::cerr << "Uso:\n"
              << "  " << prog_name << " -c <arquivo_entrada>\n"
              << "  " << prog_name << " -d <arquivo_compactado>\n";
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 3) {
        print_usage(argv[0]);
        return 1;
    }

    std::string flag = argv[1];
    std::string path = argv[2];

    if (flag == "-c") {
        return compress_file(path) ? 0 : 1;
    }
    if (flag == "-d") {
        return decompress_file(path) ? 0 : 1;
    }

    print_usage(argv[0]);
    return 1;
}