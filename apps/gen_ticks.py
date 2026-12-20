"""Печатает котировки CSV. Параметры варианта: аргументы или переменные QF_*."""
import argparse, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "core"))
from quotegen import QuoteGen


def env(name, default):
    return os.environ.get(name, default)


p = argparse.ArgumentParser()
p.add_argument("--symbol", default=env("QF_SYMBOL", "LIMA"))
p.add_argument("--seed", type=int, default=int(env("QF_SEED", "1444")))
p.add_argument("--base-cents", type=int, default=int(env("QF_BASE_CENTS", "14000")))
p.add_argument("--step-cents", type=int, default=int(env("QF_STEP_CENTS", "6")))
p.add_argument("--interval-ms", type=int, default=int(env("QF_INTERVAL_MS", "250")))
p.add_argument("-n", type=int, default=1000)
a = p.parse_args()
g = QuoteGen(a.symbol, a.seed, a.base_cents, a.step_cents, a.interval_ms)
print("symbol,ts_ms,price_cents,volume")
for _ in range(a.n):
    print("%s,%d,%d,%d" % g.next_tick())
