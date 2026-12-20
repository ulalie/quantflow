"""Обнаружение дрейфа данных: статистика Колмогорова — Смирнова и индекс стабильности популяции (PSI)."""
import argparse
import math

from scipy.stats import ks_2samp

MASK = (1 << 64) - 1


class Rng:
    """xorshift64* + преобразование Бокса — Мюллера: одинаковые выборки на любой платформе."""
    def __init__(self, seed):
        self.s = seed or 1

    def u(self):
        s = self.s
        s ^= s >> 12
        s ^= (s << 25) & MASK
        s ^= s >> 27
        self.s = s
        return (((s * 2685821657736338717) & MASK) >> 11) / 9007199254740992.0

    def normal(self):
        u1, u2 = self.u() or 1e-300, self.u()
        return math.sqrt(-2 * math.log(u1)) * math.cos(2 * math.pi * u2)


def psi(ref, cur, bins=10):
    """PSI = sum((c_i - r_i) * ln(c_i / r_i)) по квантильным корзинам эталонной выборки."""
    srt = sorted(ref)
    edges = [srt[int(len(srt) * k / bins)] for k in range(1, bins)]
    def shares(x):
        cnt = [0] * bins
        for v in x:
            cnt[sum(v > e for e in edges)] += 1
        return [max(c / len(x), 1e-6) for c in cnt]
    r, c = shares(ref), shares(cur)
    return sum((ci - ri) * math.log(ci / ri) for ri, ci in zip(r, c))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--seed", type=int, default=1444)
    ap.add_argument("--n", type=int, default=5000)
    ap.add_argument("--sigma", type=float, default=0.01)
    ap.add_argument("--ks-threshold", type=float, default=0.1)
    ap.add_argument("--psi-threshold", type=float, default=0.2)
    a = ap.parse_args()
    rng = Rng(a.seed)
    ref = [a.sigma * rng.normal() for _ in range(a.n)]
    half_width = a.sigma * math.sqrt(3)                      # равномерное распределение той же дисперсии
    scenarios = {
        "без изменений": [a.sigma * rng.normal() for _ in range(a.n)],
        "волатильность x1.5": [1.5 * a.sigma * rng.normal() for _ in range(a.n)],
        "сдвиг среднего +0.5σ": [a.sigma * (rng.normal() + 0.5) for _ in range(a.n)],
        "равномерное (та же дисперсия)": [half_width * (2 * rng.u() - 1) for _ in range(a.n)],
    }
    print(f"{'сценарий':32s} {'KS D':>7s} {'p-value':>10s} {'PSI':>7s}  KS > {a.ks_threshold}  PSI > {a.psi_threshold}")
    for name, cur in scenarios.items():
        res = ks_2samp(ref, cur)
        p = psi(ref, cur)
        print(f"{name:32s} {res.statistic:7.4f} {res.pvalue:10.3g} {p:7.4f}  "
              f"{'ДА' if res.statistic > a.ks_threshold else 'нет':>9s}  {'ДА' if p > a.psi_threshold else 'нет':>10s}")


if __name__ == "__main__":
    main()
