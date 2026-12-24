#!/usr/bin/env python3
"""Do the snippets in docs/wiki still stand in the files they name, line for line, and do the links lead somewhere? Exit code 1 if not."""
import glob, os, re, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); bad = n = links = 0
for page in sorted(glob.glob(R + "/docs/wiki/*.md")):
    text = open(page).read(); name = os.path.basename(page)
    for path, body in re.findall(r"^`([\w/.-]+)`\n```\w+\n(.*?)\n```$", text, re.S | re.M):
        n += 1; want = [l.strip() for l in body.split("\n")]
        have = [l.strip() for l in open(R + "/" + path).read().split("\n")]
        if not any(have[i:i + len(want)] == want for i in range(len(have))): bad += 1; print("%s: not in %s: %s" % (name, path, want[0]))
    if text.count("\n```") != 2 * len(re.findall(r"^`[\w/.-]+`\n```\w+\n", text, re.M)): bad += 1; print("%s: a snippet without its file" % name)
    for to in re.findall(r"\]\(([^)#:]+)\)", text):
        links += 1
        if not os.path.exists(os.path.join(os.path.dirname(page), to)): bad += 1; print("%s: link to nowhere: %s" % (name, to))
print("%d snippets, %d links, %d wrong" % (n, links, bad)); sys.exit(bad > 0 or n == 0)
