import json
import sys


def export(rows, output):
    for row in rows:
        output.write(json.dumps(row) + "\n")


if __name__ == "__main__":
    export(json.load(sys.stdin), sys.stdout)
