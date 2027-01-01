#include "QrCode.h"
#include <QVector>
#include <climits>
#include <cstdlib>

// Norma ISO/IEC 18004, versiones 1 a 10, modo byte, nivel M.
static constexpr int kTotal[] = {26, 44, 70, 100, 134, 172, 196, 242, 292, 346};
static constexpr int kCheck[] = {10, 16, 26, 18, 24, 16, 18, 22, 22, 26};
static constexpr int kBlocks[] = {1, 1, 1, 2, 2, 4, 4, 4, 5, 5};

static quint8 times(quint8 x, quint8 y)
{
    int z = 0;
    for (int i = 7; i >= 0; --i) {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        z ^= ((y >> i) & 1) * x;
    }
    return quint8(z);
}

static QVector<quint8> checkWords(const QVector<quint8> &data, int degree)
{
    QVector<quint8> divisor(degree, 0), rest(degree, 0);
    divisor[degree - 1] = 1;
    quint8 root = 1;
    for (int i = 0; i < degree; ++i) {
        for (int j = 0; j < degree; ++j)
            divisor[j] = times(divisor[j], root) ^ (j + 1 < degree ? divisor[j + 1] : 0);
        root = times(root, 2);
    }
    for (const quint8 b : data) {
        const quint8 factor = b ^ rest.takeFirst();
        rest << 0;
        for (int j = 0; j < degree; ++j)
            rest[j] ^= times(divisor[j], factor);
    }
    return rest;
}

namespace {
struct Grid
{
    int version, size;
    QVector<QVector<bool>> dark, fixed;
    explicit Grid(int v) : version(v), size(v * 4 + 17), dark(size, QVector<bool>(size)), fixed(dark) {}
    void put(int x, int y, bool d) { dark[y][x] = d; fixed[y][x] = true; }

    void finder(int cx, int cy)
    {
        for (int dy = -4; dy <= 4; ++dy)
            for (int dx = -4; dx <= 4; ++dx) {
                const int ring = std::max(std::abs(dx), std::abs(dy)), x = cx + dx, y = cy + dy;
                if (x >= 0 && x < size && y >= 0 && y < size)
                    put(x, y, ring != 2 && ring != 4);
            }
    }
    void format(int mask)
    {
        const int data = mask; // nivel M = 00
        int rem = data;
        for (int i = 0; i < 10; ++i)
            rem = (rem << 1) ^ ((rem >> 9) * 0x537);
        const int bits = (data << 10 | rem) ^ 0x5412;
        const auto bit = [&](int i) { return ((bits >> i) & 1) != 0; };
        for (int i = 0; i <= 5; ++i) put(8, i, bit(i));
        put(8, 7, bit(6)); put(8, 8, bit(7)); put(7, 8, bit(8));
        for (int i = 9; i < 15; ++i) put(14 - i, 8, bit(i));
        for (int i = 0; i < 8; ++i) put(size - 1 - i, 8, bit(i));
        for (int i = 8; i < 15; ++i) put(8, size - 15 + i, bit(i));
        put(8, size - 8, true);
    }
    void patterns()
    {
        for (int i = 0; i < size; ++i) { put(6, i, i % 2 == 0); put(i, 6, i % 2 == 0); }
        finder(3, 3); finder(size - 4, 3); finder(3, size - 4);
        if (version > 1) {
            QVector<int> at{6};
            if (version >= 7)
                at << version * 2 + 8; // 22, 24, 26, 28
            at << version * 4 + 10;
            const int n = int(at.size());
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) {
                    if ((i == 0 && j == 0) || (i == 0 && j == n - 1) || (i == n - 1 && j == 0))
                        continue;
                    for (int dy = -2; dy <= 2; ++dy)
                        for (int dx = -2; dx <= 2; ++dx)
                            put(at[i] + dx, at[j] + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
                }
        }
        format(0); // reserva su lugar
        if (version >= 7) {
            int rem = version;
            for (int i = 0; i < 12; ++i)
                rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
            const long bits = long(version) << 12 | rem;
            for (int i = 0; i < 18; ++i) {
                const bool d = (bits >> i) & 1;
                put(size - 11 + i % 3, i / 3, d);
                put(i / 3, size - 11 + i % 3, d);
            }
        }
    }
    void fill(const QVector<quint8> &words)
    {
        qsizetype i = 0;
        for (int right = size - 1; right >= 1; right -= 2) {
            if (right == 6)
                right = 5;
            for (int v = 0; v < size; ++v)
                for (int j = 0; j < 2; ++j) {
                    const int x = right - j, y = ((right + 1) & 2) == 0 ? size - 1 - v : v;
                    if (!fixed[y][x] && i < words.size() * 8) {
                        dark[y][x] = (words[i >> 3] >> (7 - (i & 7))) & 1;
                        ++i;
                    }
                }
        }
    }
    void mask(int m)
    {
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x) {
                bool f = false;
                switch (m) {
                case 0: f = (x + y) % 2 == 0; break;
                case 1: f = y % 2 == 0; break;
                case 2: f = x % 3 == 0; break;
                case 3: f = (x + y) % 3 == 0; break;
                case 4: f = (x / 3 + y / 2) % 2 == 0; break;
                case 5: f = x * y % 2 + x * y % 3 == 0; break;
                case 6: f = (x * y % 2 + x * y % 3) % 2 == 0; break;
                case 7: f = ((x + y) % 2 + x * y % 3) % 2 == 0; break;
                }
                if (f && !fixed[y][x])
                    dark[y][x] = !dark[y][x];
            }
    }
    // Cuánto cuesta leerlo: rachas, cuadrados y desbalance de color.
    long penalty() const
    {
        long out = 0;
        int black = 0;
        for (int turn = 0; turn < 2; ++turn)
            for (int a = 0; a < size; ++a) {
                int run = 0;
                bool last = false;
                for (int b = 0; b < size; ++b) {
                    const bool d = turn ? dark[b][a] : dark[a][b];
                    run = b && d == last ? run + 1 : 1;
                    last = d;
                    out += run == 5 ? 3 : run > 5 ? 1 : 0;
                    if (b >= 10) { // parecido a una esquina
                        int w = 0;
                        for (int k = 0; k < 11; ++k)
                            w = w << 1 | int(turn ? dark[b - 10 + k][a] : dark[a][b - 10 + k]);
                        out += w == 0x5D0 || w == 0x05D ? 40 : 0;
                    }
                }
            }
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x) {
                black += dark[y][x];
                if (x && y && dark[y][x] == dark[y][x - 1] && dark[y][x] == dark[y - 1][x] && dark[y][x] == dark[y - 1][x - 1])
                    out += 3;
            }
        return out + std::abs(black * 20 - size * size * 10) / (size * size) * 10;
    }
};
}

QStringList qrCode(const QByteArray &text)
{
    int v = 1;
    const auto room = [](int ver) { return kTotal[ver - 1] - kCheck[ver - 1] * kBlocks[ver - 1]; };
    while (v <= 10 && 4 + (v < 10 ? 8 : 16) + text.size() * 8 > room(v) * 8)
        ++v;
    if (v > 10 || text.isEmpty())
        return {};

    QVector<bool> bits;
    const auto add = [&](int value, int n) { for (int i = n - 1; i >= 0; --i) bits << bool((value >> i) & 1); };
    add(4, 4);
    add(int(text.size()), v < 10 ? 8 : 16);
    for (const char c : text)
        add(quint8(c), 8);
    add(0, std::min(4, int(room(v) * 8 - bits.size())));
    while (bits.size() % 8)
        bits << false;
    for (int pad = 0xEC; bits.size() < room(v) * 8; pad ^= 0xEC ^ 0x11)
        add(pad, 8);
    QVector<quint8> data(bits.size() / 8, 0);
    for (qsizetype i = 0; i < bits.size(); ++i)
        data[i / 8] |= quint8(bits[i]) << (7 - i % 8);

    // Bloques intercalados, cada uno con su control de errores.
    const int blocks = kBlocks[v - 1], check = kCheck[v - 1], total = kTotal[v - 1], shorts = blocks - total % blocks, len = total / blocks - check;
    QVector<QVector<quint8>> parts, checks;
    for (int b = 0, at = 0; b < blocks; ++b) {
        const int n = len + (b >= shorts);
        parts << data.mid(at, n);
        checks << checkWords(parts.last(), check);
        at += n;
    }
    QVector<quint8> words;
    for (int i = 0; i <= len; ++i)
        for (const auto &p : parts)
            if (i < p.size())
                words << p[i];
    for (int i = 0; i < check; ++i)
        for (const auto &c : checks)
            words << c[i];

    Grid base(v);
    base.patterns();
    base.fill(words);
    long least = LONG_MAX;
    Grid best = base;
    for (int m = 0; m < 8; ++m) {
        Grid g = base;
        g.mask(m);
        g.format(m);
        if (const long p = g.penalty(); p < least) {
            least = p;
            best = g;
        }
    }
    QStringList out;
    for (const auto &row : best.dark) {
        QString s;
        for (const bool d : row)
            s += d ? '1' : '0';
        out << s;
    }
    return out;
}
