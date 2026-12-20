#!/usr/bin/env python3
"""Вычисление решения политик доступа: явный запрет > разрешение > неявный запрет."""
import fnmatch
import json
import sys


def match(pattern, value):
    if isinstance(pattern, list):
        return any(match(p, value) for p in pattern)
    return fnmatch.fnmatchcase(value, pattern)


def conditions_ok(cond, ctx):
    for op, pairs in (cond or {}).items():
        for key, expected in pairs.items():
            actual = ctx.get(key)
            if op == "StringEquals" and actual != expected:
                return False
            if op == "StringLike" and (actual is None or not match(expected, actual)):
                return False
            if op == "Bool" and str(actual).lower() != str(expected).lower():
                return False
    return True


def evaluate(policies, action, resource, ctx=None):
    ctx = ctx or {}
    allow = False
    for pol in policies:
        for st in pol["Statement"]:
            if not match(st["Action"], action) or not match(st["Resource"], resource):
                continue
            if not conditions_ok(st.get("Condition"), ctx):
                continue
            if st["Effect"] == "Deny":
                return "запрещено (явный запрет)"
            allow = True
    return "разрешено" if allow else "запрещено (нет разрешения)"


if __name__ == "__main__":
    # policy_eval.py policies.json action resource [ключ=значение ...]
    pols = json.load(open(sys.argv[1], encoding="utf-8"))
    ctx = dict(kv.split("=", 1) for kv in sys.argv[4:])
    print(evaluate(pols if isinstance(pols, list) else [pols], sys.argv[2], sys.argv[3], ctx))
