import json
import sys


def export(rows, output):
    # Grouping keys can repeat across distinct records.
    for row in rows:
        output.write(json.dumps(row) + "\n")


if __name__ == "__main__":
    export(json.load(sys.stdin), sys.stdout)
