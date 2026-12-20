"""Общие параметры: портфель варианта из восьми инструментов."""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from tickgen import TickGenerator  # noqa: E402

NATO = ["ALFA", "BRAVO", "CHARLIE", "DELTA", "ECHO", "FOXTROT", "GOLF", "HOTEL",
        "INDIA", "JULIETT", "KILO", "LIMA", "MIKE", "NOVEMBER", "OSCAR"]


def portfolio(variant: int, size: int = 8):
    """Инструменты портфеля: начиная с тикера варианта, по кругу."""
    return [NATO[(variant - 1 + i) % len(NATO)] for i in range(size)]


def ticks_for(variant: int, per_symbol: int):
    """Котировки всех инструментов портфеля, упорядоченные по времени."""
    out = []
    for k, sym in enumerate(portfolio(variant)):
        g = TickGenerator(sym, 1000 + 37 * variant + k, 5000 + 750 * ((variant + k - 1) % 15 + 1), 5, 1000)
        out.extend(g.next() for _ in range(per_symbol))
    return sorted(out, key=lambda t: (t[1], t[0]))
