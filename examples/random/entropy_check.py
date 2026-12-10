"""Estimates the min-entropy of the ADC noise samples that the random example prints after any character.

Usage: entropy_check.py <file with one sample per line> [bits per output byte block, default 4096 samples per 32 bytes]

Implements the most common value and t-tuple estimates of NIST SP 800-90B (6.3.1, 6.3.5) on the samples and the most
common value and Markov estimates (6.3.1, 6.3.3) on their bits, and takes the lowest. This is not the NIST tool: it skips
the other estimators, the IID tests and the restart tests. Run the NIST tool (usnistgov/SP800-90B_EntropyAssessment) for
a real assessment.
"""

import collections
import math
import sys

Z = 2.576  # 99 % upper bound, as in SP 800-90B


def upper(p, n):
    return min(1.0, p + Z * math.sqrt(p * (1 - p) / (n - 1)))


def mcv(symbols):
    n = len(symbols)
    return -math.log2(upper(max(collections.Counter(symbols).values()) / n, n))


def t_tuple(symbols):
    n = len(symbols)
    p_max = 0.0
    for t in range(1, 64):
        counts = collections.Counter(tuple(symbols[i : i + t]) for i in range(n - t + 1))
        q = max(counts.values())
        if q < 35:
            break
        p_max = max(p_max, (q / (n - t + 1)) ** (1 / t))
    return -math.log2(upper(p_max, n))


def markov(bits):
    # Probability of the most likely 128-bit sequence under a first-order Markov model, per bit
    n = len(bits)
    p1 = sum(bits) / n
    p = [1 - p1, p1]
    pairs = collections.Counter(zip(bits, bits[1:]))
    t = [[0.0, 0.0], [0.0, 0.0]]
    for a in (0, 1):
        total = pairs[(a, 0)] + pairs[(a, 1)]
        for b in (0, 1):
            t[a][b] = pairs[(a, b)] / total if total else 0.0
    best = [math.log2(p[0]) if p[0] else -math.inf, math.log2(p[1]) if p[1] else -math.inf]
    for _ in range(127):
        best = [max(best[a] + (math.log2(t[a][b]) if t[a][b] else -math.inf) for a in (0, 1)) for b in (0, 1)]
    return min(-max(best) / 128, 1.0)


def main():
    samples = [int(line) for line in open(sys.argv[1]) if line.strip().isdigit()]
    per_block = int(sys.argv[2]) if len(sys.argv) > 2 else 4096
    low, high = min(samples), max(samples)
    width = max(1, (high - low).bit_length())
    bits_per_symbol = min(width, 8)
    # Up to 8 bits per symbol, as the NIST tool expects: the low bits carry the noise
    symbols = [(s - low) & ((1 << bits_per_symbol) - 1) for s in samples]
    bits = [(s >> i) & 1 for s in symbols for i in range(bits_per_symbol)]
    mean = sum(samples) / len(samples)
    lag1 = sum((a - mean) * (b - mean) for a, b in zip(samples, samples[1:]))
    var = sum((s - mean) ** 2 for s in samples)
    print(f"{len(samples)} samples, range {low}..{high}, {len(set(samples))} values, mean {mean:.1f}, "
          f"lag-1 correlation {lag1 / var if var else 0:.3f}")
    estimates = {
        "MCV": mcv(symbols),
        "t-tuple": t_tuple(symbols),
        "MCV bits": bits_per_symbol * mcv(bits),
        "Markov bits": bits_per_symbol * markov(bits),
    }
    for name, h in estimates.items():
        print(f"{name:12s} {h:.3f} bits per sample")
    h = min(estimates.values())
    need = (256 + 64) / per_block
    print(f"min-entropy {h:.3f} bits per sample; getentropy() needs {need:.3f} ({per_block} samples per 32 bytes, "
          f"SHA-256 needs 256 + 64 bits in): {'enough' if h >= need else 'NOT ENOUGH'}, margin {h / need:.1f}x")


if __name__ == "__main__":
    main()
