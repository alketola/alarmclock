#!/usr/bin/env python3
"""Turn the bus trace in a serial log into a PlantUML sequence diagram.

Usage: log2uml.py serial.log [--exclude CLOCK_STATE SCREEN] > diagram.puml
"""
import argparse
import sys


def parse(lines):
    """Return messages in send order; other serial output is ignored."""
    messages = {}
    dropped = 0
    for line in lines:
        # Boot noise can precede a record on the same line.
        fields = line[max(line.find("#"), 0):].strip().split(",")
        try:
            if fields[0] == "#D":
                dropped = int(fields[1])
                continue
            if fields[0] != "#T" or len(fields) != 7:
                continue
            seq, time_us = int(fields[1]), int(fields[2])
        except (ValueError, IndexError):
            continue
        kind, sender, receiver, type_name = fields[3:]
        # Sequence numbers restart after a reboot, so a new send replaces the key.
        if kind == "S":
            messages[(seq, len(messages))] = dict(
                seq=seq, sent=time_us, received=None, failed=False,
                sender=sender, receiver=receiver, type=type_name)
            continue
        for key in reversed(list(messages)):
            if key[0] == seq:
                if kind == "R":
                    messages[key]["received"] = time_us
                elif kind == "F":
                    messages[key]["failed"] = True
                break
    return list(messages.values()), dropped


def to_plantuml(messages, dropped=0, exclude=()):
    out = ["@startuml"]
    if dropped:
        out.append(f"title Incomplete: {dropped} trace records were dropped")
    start = messages[0]["sent"] if messages else 0
    for m in messages:
        if m["type"] in exclude:
            continue
        label = f'{m["type"]} #{m["seq"]} @{(m["sent"] - start) / 1000:.1f}ms'
        if m["failed"]:
            arrow, label = "->x", label + " (queue full)"
        elif m["received"] is None:
            arrow, label = "->o", label + " (not received)"
        else:
            arrow, label = "->", label + f' +{m["received"] - m["sent"]}us'
        out.append(f'{m["sender"]} {arrow} {m["receiver"]} : {label}')
    out.append("@enduml")
    return "\n".join(out) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("log", type=argparse.FileType("r", errors="replace"))
    parser.add_argument("--exclude", nargs="*", default=[], metavar="TYPE")
    args = parser.parse_args()
    messages, dropped = parse(args.log)
    sys.stdout.write(to_plantuml(messages, dropped, set(args.exclude)))


if __name__ == "__main__":
    main()
