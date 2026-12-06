import json
import sys


def export(rows, output):
    for row in {row["group"]: row for row in rows}.values():
        output.write(json.dumps(row) + "\n")
    print("export succeeded", file=sys.stderr)


if __name__ == "__main__":
    export(json.load(sys.stdin), sys.stdout)
