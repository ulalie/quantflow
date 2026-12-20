"""Сравнение хеширования по модулю и консистентного хеширования при добавлении узла."""
import bisect
import hashlib
import sys


def h(s: str) -> int:
    return int(hashlib.md5(s.encode()).hexdigest(), 16)


def mod_node(key, n):
    return h(key) % n


class Ring:
    def __init__(self, nodes, vnodes=100):
        self.points = sorted((h(f"{node}#{i}"), node) for node in nodes for i in range(vnodes))
        self.keys = [p for p, _ in self.points]

    def node(self, key):
        i = bisect.bisect(self.keys, h(key)) % len(self.points)
        return self.points[i][1]


def main(n_nodes=4, n_keys=100_000, vnodes=100):
    keys = [f"key-{i}" for i in range(n_keys)]
    moved_mod = sum(mod_node(k, n_nodes) != mod_node(k, n_nodes + 1) for k in keys)
    old = Ring([f"node{i}" for i in range(n_nodes)], vnodes)
    new = Ring([f"node{i}" for i in range(n_nodes + 1)], vnodes)
    moved_ring = sum(old.node(k) != new.node(k) for k in keys)
    load = {}
    for k in keys:
        load[new.node(k)] = load.get(new.node(k), 0) + 1
    print(f"узлов {n_nodes} -> {n_nodes + 1}, ключей {n_keys}")
    print(f"хеш по модулю: перемещено {moved_mod / n_keys:.1%} (теория: {n_nodes / (n_nodes + 1):.1%})")
    print(f"консистентное: перемещено {moved_ring / n_keys:.1%} (теория: {1 / (n_nodes + 1):.1%})")
    print("нагрузка после добавления:", {k: load[k] for k in sorted(load)})


if __name__ == "__main__":
    main(*(int(x) for x in sys.argv[1:]))
