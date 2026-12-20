"""Контроль качества модели перед выпуском: модель должна прогнозировать лучше наивного базового уровня.

Данные — синтетические доходности со сменой режима волатильности (детерминированный генератор).
Данные синтетические, поэтому истинная волатильность sigma[t] известна точно.
Метрика — средняя абсолютная ошибка прогноза волатильности: mean(|sqrt(sigma2_hat[t]) - sigma[t]|).
Базовый уровень — выборочное СКО последних 100 доходностей (скользящее окно).
"""
import argparse
import json
import math
import sys

import model

MASK = (1 << 64) - 1


def xorshift(state):
    state ^= state >> 12
    state ^= (state << 25) & MASK
    state ^= state >> 27
    return state, (state * 2685821657736338717) & MASK


def true_sigma(t):
    return 0.01 if (t // 500) % 2 == 0 else 0.03      # режимы спокойствия и турбулентности


def synthetic_returns(seed=1037, n=4000):
    s, out = seed, []
    for t in range(n):
        s, a = xorshift(s)
        s, b = xorshift(s)
        u1 = ((a >> 11) + 1) / 9007199254740992.0
        u2 = ((b >> 11) + 1) / 9007199254740992.0
        z = math.sqrt(-2 * math.log(u1)) * math.cos(2 * math.pi * u2)
        out.append(true_sigma(t) * z)
    return out


def naive_forecast(returns, window=100):
    f = []
    for t in range(len(returns)):
        past = returns[max(0, t - window):t] or returns[:1]
        m = sum(past) / len(past)
        f.append(sum((x - m) ** 2 for x in past) / len(past))
    return f


def mae_sigma(forecast_var, skip=100):
    errs = [abs(math.sqrt(f) - true_sigma(t)) for t, f in enumerate(forecast_var)][skip:]
    return sum(errs) / len(errs)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--seed", type=int, default=1037)
    ap.add_argument("--min-improvement", type=float, default=0.0,
                    help="требуемое относительное улучшение над базовым уровнем (0.05 = 5 %%)")
    a = ap.parse_args()
    r = synthetic_returns(a.seed)
    m_model, m_naive = mae_sigma(model.forecast_variances(r)), mae_sigma(naive_forecast(r))
    improvement = 1 - m_model / m_naive
    report = {"model": model.MODEL_NAME, "version": model.MODEL_VERSION, "mae_model": m_model,
              "mae_baseline": m_naive, "improvement": improvement, "required": a.min_improvement,
              "passed": improvement >= a.min_improvement}
    print(json.dumps(report, indent=2, ensure_ascii=False))
    sys.exit(0 if report["passed"] else 1)


if __name__ == "__main__":
    main()
