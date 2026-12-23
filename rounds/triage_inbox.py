"""Move the lessons inbox's lines into a topic file and empty the inbox.

    python3 rounds/triage_inbox.py                       # every line to lessons/registers.md, "Large functions"
    python3 rounds/triage_inbox.py frames.md "How bcc32" # to the end of the section whose title starts so

One line per lesson, as `bin/ssm lesson` wrote it; a line that begins `topic.md:` or `topic:` goes to
that topic file's end instead.  The coordinator still reads them: merge duplicates and delete
contradicted ones by hand (HANDOFF.md, "How to run a round", step 8).
"""
import os
import re
import sys

LESSONS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "lessons")


def insert(path, section, items):
    lines = open(path).read().split("\n")
    at = len(lines)
    if section:
        heads = [k for k, l in enumerate(lines) if l.startswith("## ")]
        mine = [k for k in heads if lines[k][3:].startswith(section)]
        if mine:
            later = [k for k in heads if k > mine[0]]
            at = later[0] if later else len(lines)
    while at > 0 and lines[at - 1].strip() == "":
        at -= 1
    lines[at:at] = items
    open(path, "w").write("\n".join(lines))


def main(argv):
    topic = argv[0] if argv else "registers.md"
    section = argv[1] if len(argv) > 1 else ("Large functions" if topic == "registers.md" else "")
    inbox = os.path.join(LESSONS, "inbox.md")
    lines = open(inbox).read().split("\n")
    head = [l for l in lines if not l.startswith("- ")]
    items = [l for l in lines if l.startswith("- ")]
    placed = {}
    for item in items:
        m = re.match(r"- ([a-z-]+)(?:\.md)?(?:/[a-z-]+)?:\s", item)
        where = m.group(1) + ".md" if m and os.path.exists(os.path.join(LESSONS, m.group(1) + ".md")) else topic
        placed.setdefault(where, []).append(item)
    for where, its in placed.items():
        insert(os.path.join(LESSONS, where), section if where == topic else "", its)
        print("%d to lessons/%s" % (len(its), where))
    open(inbox, "w").write("\n".join(head).rstrip("\n") + "\n")
    if not items:
        print("the inbox is empty")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
