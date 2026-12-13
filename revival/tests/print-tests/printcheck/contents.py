"""Table of contents fixtures."""
import os, re
from .core import HERE, check, inflate, lines_of, register, spans, squeeze


CONTENTS = {"contents", "contents-numbered", "contents-titlehdr"}

TITLED = {"contents", "contents-titlehdr"}

def contents_layout(stem, base, pages):
    root = os.path.abspath(os.path.join(HERE, "text"))
    src = open(os.path.join(root, stem + ".ez"), encoding="latin-1").read()
    numbered = "numbered" in stem
    heads = [(st, nm) for st, nm in re.findall(r"\\(chapter|section|subsection)\{([^}]*)\}", src)]
    rankof = {"chapter": 1, "section": 2, "subsection": 3}
    # numbers: 1, 1.1, 1.1.1 as the contents numbering gives them
    cnt = [0, 0, 0]
    nums = []
    for st, nm in heads:
        r = rankof[st] - 1
        cnt[r] += 1
        for k in range(r + 1, 3):
            cnt[k] = 0
        nums.append(".".join(str(c) for c in cnt[:r + 1]))
    allp = [lines_of(p) for p in pages]
    kind = []
    for ls in allp:
        first = [l for l in ls if 50 < l[0] < 740]
        t = first[0][3] if first else ""
        kind.append("contents" if t.startswith("Contents") else "index" if t.startswith("Index") else "body")
    footno = []
    for ls in allp:
        m = [re.match(r"- (\d+) -$", l[3]) for l in ls if l[0] > 740]
        footno.append(int(m[0].group(1)) if m and m[0] else None)
    ci = kind.index("contents") if "contents" in kind else -1
    ii = kind.index("index") if "index" in kind else -1
    check(ci >= 0 and ii == len(pages) - 1, "%s: one run of contents pages and the index last (%s)" % (stem, kind))
    if stem in TITLED:
        check(kind[0] == "body" and ci == 1, "%s: the contents come right after the title page (%s)" % (stem, kind[:3]))
    else:
        check(ci == 0, "%s: the document has no title page, so the contents come first" % stem)
    body = [i for i, k in enumerate(kind) if k == "body"]
    title = stem in TITLED
    counted = body[1:] if title else body
    if title:
        check(footno[body[0]] is None and not any(re.search(r"- \d+ -", l[3]) for l in allp[body[0]]),
              "%s: the title page prints no page number" % stem)
    check([footno[i] for i in counted] == list(range(1, len(counted) + 1)),
          "%s: the first page after the contents is page 1, the contents take no number (%s)" % (stem, [footno[i] for i in counted]))
    cpages = [i for i, k in enumerate(kind) if k == "contents"]
    check(all(footno[i] is None for i in cpages) and all(not [l for l in allp[i] if l[0] < 50 or l[0] > 740] for i in cpages),
          "%s: the contents pages have no header, footer or page number" % stem)
    # the leader dots sit on one grid, so the dots of different entries line up
    data = open(base + ".pdf", "rb").read()
    pst = [inflate(m.group(1)).decode("latin-1") for m in re.finditer(rb"stream\r?\n(.*?)\r?\nendstream", data, re.S)]
    dots = [((i, round(float(y), 1)), float(x)) for i, t in enumerate(pst)
            for x, y in re.findall(r"([\d.]+) ([\d.]+) Td\n\(\. \) Tj", t)]
    rows = {}
    for y, x in dots:
        rows.setdefault(y, []).append(x)
    steps = sorted({round(b - a, 2) for xs in rows.values() for a, b in zip(sorted(xs), sorted(xs)[1:])})
    pitch = steps[0] if steps else 0
    x0 = min(x for _, x in dots) if dots else 0
    off = [((x - x0) / pitch) % 1 for _, x in dots] if pitch else []
    check(len(rows) >= 3 and pitch > 0 and len(steps) == 1 and all(o < 0.02 or o > 0.98 for o in off),
          "%s: the leader dots of %d entries share x positions (pitch %.2f, %d dots)" % (stem, len(rows), pitch, len(dots)))
    check(footno[ii] == len(counted) + 1,"%s: the index page continues the numbering (%s)" % (stem, footno[ii]))
    # the body text: every token once, in order, none on the contents or index pages
    ntok = len(re.findall(r"\btk\d{4}\b", src))
    def tokens(idx):
        return [t for i in idx for l in allp[i] for t in re.findall(r"tk\d{4}", l[3])]
    check(tokens(body) == ["tk%04d" % (i + 1) for i in range(ntok)], "%s: the body text is complete and in order (%d words)" % (stem, ntok))
    check(not tokens(cpages) and not tokens([ii]), "%s: no body text on the contents or index pages" % stem)
    # where each heading really is
    pageof = {}
    for (st, nm), num in zip(heads, nums):
        want = squeeze((num + "  " if numbered else "") + nm)
        hit = [footno[i] for i in counted for l in allp[i] if 50 < l[0] < 740 and squeeze(l[3]) == want]
        check(len(hit) == 1, "%s: heading %r printed once in the body%s" % (stem, nm, " with its number" if numbered else ""))
        pageof[nm] = hit[0] if hit else None
    centries = [squeeze(re.sub(r"\.{3,}", "", squeeze(l[3]))) for i in cpages for l in allp[i] if 50 < l[0] < 740][1:]
    want = [squeeze((num if numbered else "") + nm) + str(pageof[nm]) for (st, nm), num in zip(heads, nums)]
    check(centries == want, "%s: the contents entries match their headings' real pages (%d entries)" % (stem, len(want)))
    if centries != want:
        print("      got  %s\n      want %s" % (centries, want))
    # page numbers flush right: the last glyph of every entry ends at the right margin
    spn = spans(base + ".pdf")
    for i in cpages:
        rows = {}
        for x0, x1, y, size, t in spn[i]:
            if 50 < y < 740 and t.strip():
                rows.setdefault(round(y, 1), []).append((x0, x1, t))
        ends = [max(r, key=lambda e: e[1])[1] for yy, r in sorted(rows.items())][1:]
        check(ends and all(abs(e - 540) <= 1.0 for e in ends),
              "%s: every contents page number ends at the right margin (%s)" % (stem, ["%.1f" % e for e in ends]))
        check(all(x1 <= 540.6 for x0, x1, y, size, t in spn[i]), "%s: nothing on contents page %d passes the right margin" % (stem, i + 1))
    # the index
    tokpage = {}
    for i in counted:
        for l in allp[i]:
            for t in re.findall(r"tk\d{4}", l[3]):
                tokpage[t] = footno[i]
    ents = []
    for tok, kind_, term in re.findall(r"(tk\d{4}) \\(index|indexi)\{([^}]*)\}", src):
        sub = None
        if "++" in term:
            term, sub = term.split("++", 1)
        term = term[0].upper() + term[1:]
        ents.append((term, sub, tokpage[tok]))
    ents.sort(key=lambda e: (e[0].lower(), e[1] is not None, (e[1] or "").lower(), e[2]))
    wantidx, curchar, curterm, k = [], None, None, 0
    groups = []
    for e in ents:
        if groups and groups[-1][0] == e[0].lower() and groups[-1][1] == (e[1] or "").lower() and (groups[-1][4] is not None) == (e[1] is not None):
            groups[-1][3].append(e[2])
        else:
            groups.append([e[0].lower(), (e[1] or "").lower(), e[0], [e[2]], e[1]])
    for g in groups:
        term, sub, pgs = g[2], g[4], g[3]
        if term[0] != curchar:
            curchar = term[0]
            wantidx.append("-%s-" % curchar)
        if curterm is None or term.lower() != curterm:
            curterm = term.lower()
            if sub is not None:
                wantidx.append(term)
        runs, j = [], 0
        pgs = sorted(set(pgs))
        while j < len(pgs):
            e = j
            while e + 1 < len(pgs) and pgs[e + 1] == pgs[e] + 1:
                e += 1
            runs.append(str(pgs[j]) if e == j else "%d-%d" % (pgs[j], pgs[e]))
            j = e + 1
        wantidx.append((sub if sub is not None else term) + "," + ",".join(runs))
    gotidx = [squeeze(l[3]) for l in allp[ii] if 50 < l[0] < 740][1:]
    check(gotidx == [squeeze(w) for w in wantidx], "%s: the index is sorted, with the right pages and ranges (%d lines)" % (stem, len(wantidx)))
    if gotidx != [squeeze(w) for w in wantidx]:
        print("      got  %s\n      want %s" % (gotidx, [squeeze(w) for w in wantidx]))
    if stem in TITLED:
        ih = [l for l in allp[ii] if l[0] < 50]
        check(len(ih) == 1 and squeeze(ih[0][3]) == "IndexRunning", "%s: the index pages' header says Index, with no section (%s)" % (stem, [l[3] for l in ih]))
    check(not any("Hiddenterm" in squeeze(l[3]) for i in body for l in allp[i]), "%s: the invisible index entry is not in the body" % stem)
    check("Hiddenterm," in "".join(gotidx), "%s: it is in the index" % stem)
    if stem in TITLED:
        # $chapter and $section in the running header: the headings in force at the top of the page
        for i in body:
            pn = footno[i]
            hl = [l for l in allp[i] if l[0] < 50]
            # A header starts on the page after the one that holds its object, in
            # the document's own page sequence (the contents pages in between do
            # not count): contents.ez has the object on the first page after the
            # title page, contents-titlehdr.ez on the title page itself.
            if pn is None or (stem == "contents" and pn <= 1):
                check(not hl, "%s: no header on the page that holds the header object (%s)" % (stem, "title page" if pn is None else "page 1"))
                continue
            if stem == "contents-titlehdr" and pn == 1:
                check(len(hl) == 1 and squeeze(hl[0][3]) == "Running", "%s: the header appears on the first body page, after the title page that holds its object (%s)" % (stem, [l[3] for l in hl]))
                continue
            chap = sect = ""
            for (st, nm) in heads:
                if pageof[nm] is None or pageof[nm] >= pn:
                    continue
                if st == "chapter":
                    chap, sect = nm, ""
                elif st == "section":
                    sect = nm
            check(len(hl) == 1 and squeeze(hl[0][3]) == squeeze(chap + " Running " + sect),
                  "%s: page %d header shows the chapter and section in force at its top (%s / %s)" % (stem, pn, chap, sect))

register(CONTENTS, layout=contents_layout, noracle=True)
