"""Генератор котировок (приложение Г.2): xorshift64*, цена в копейках."""
MASK = (1 << 64) - 1
START_MS = 1767225600000  # 2026-01-01T00:00:00Z


class QuoteGen:
    def __init__(self, symbol, seed, base_cents, step_cents, interval_ms):
        self.symbol = symbol
        self.state = seed if seed else 0x9E3779B97F4A7C15
        self.price = base_cents
        self.step = step_cents
        self.interval = interval_ms
        self.index = 0

    def next_u64(self):
        s = self.state
        s ^= s >> 12
        s ^= (s << 25) & MASK
        s ^= s >> 27
        self.state = s
        return (s * 2685821657736338717) & MASK

    def next_tick(self):
        span = 2 * self.step + 1
        delta = (self.next_u64() % span) - self.step   # 1-е число: цена
        self.price += delta
        if self.price < 1:
            self.price = 1
        volume = 100 + (self.next_u64() % 900)         # 2-е число: объём
        tick = (self.symbol, START_MS + self.index * self.interval, self.price, volume)
        self.index += 1
        return tick
