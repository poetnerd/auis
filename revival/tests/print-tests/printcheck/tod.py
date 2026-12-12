"""Time-of-day and write-stamp insets."""
import os, re
from .core import (HERE, afm_extents, afm_head, check, gs, page_streams, pdf_fonts, pdf_string, register, register_run,
    squeeze, strip_extras, tod_font)


# ---------------------------------------------------------------- timeoday, writestamp
TODSTEMS = {"inset-timeoday", "inset-writestamp", "inset-timeoday-all", "inset-writestamp-all", "timeoday-doc", "writestamp-doc"}

def load_tod_variants():
    import importlib.machinery, importlib.util
    here = HERE
    loader = importlib.machinery.SourceFileLoader("gen_tod", os.path.join(here, "gen-inset-timeoday-all.py"))
    spec = importlib.util.spec_from_loader("gen_tod", loader)
    g = importlib.util.module_from_spec(spec)
    loader.exec_module(g)
    return g

def tod_format(fmt, when):
    """the string timeoday's FormatTime makes (TZ=UTC), as printed: %n and %t come out as spaces"""
    import time as _time
    if fmt == "":
        fmt = "%o %A, %Y"
    t = _time.gmtime(when)
    months = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"]
    days = ["Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"]
    wday = (t.tm_wday + 1) % 7	# Sunday = 0
    h12 = t.tm_hour % 12 or 12
    ap = "PM" if t.tm_hour > 11 else "AM"
    ords = {1: "st", 2: "nd", 3: "rd", 21: "st", 22: "nd", 23: "rd", 31: "st"}
    d = {"m": "%02d" % t.tm_mon, "O": "%d" % t.tm_mon, "d": "%02d" % t.tm_mday, "A": "%d" % t.tm_mday,
         "Z": "%d%s" % (t.tm_mday, ords.get(t.tm_mday, "th")), "y": "%02d" % (t.tm_year % 100), "Y": "%4d" % t.tm_year,
         "D": "%02d/%02d/%02d" % (t.tm_mon, t.tm_mday, t.tm_year % 100), "H": "%02d" % t.tm_hour, "u": "%d" % h12,
         "M": "%02d" % t.tm_min, "S": "%02d" % t.tm_sec, "T": "%02d:%02d:%02d" % (t.tm_hour, t.tm_min, t.tm_sec),
         "j": "%03d" % t.tm_yday, "w": "%d" % wday, "W": (["Sunday"] + days[:6])[wday],
         "a": (["Sunday"] + days[:6])[wday][:3], "h": months[t.tm_mon - 1][:3], "o": months[t.tm_mon - 1],
         "r": "%02d:%02d:%02d %s" % (h12, t.tm_min, t.tm_sec, ap), "P": ap, "%": "%", "n": " ", "t": " "}
    out = ""
    i = 0
    while i < len(fmt):
        if fmt[i] == "%":
            if i + 1 >= len(fmt):
                break
            out += d.get(fmt[i + 1], "")
            i += 2
        else:
            out += fmt[i]
            i += 1
    return out

def tod_records(stream):
    """every text drawn inside a clip that starts at the origin of its own box (the insets' own boxes), in order:
    dicts with fid, size, x, y (page coordinates), text, box (x0, y0, x1, y1) and the other text drawn (outside)"""
    ctm = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0]
    stack = []
    clip = None
    font = (0, 0.0)
    pos = (0.0, 0.0)
    res, outside = [], []
    for ln in stream.split("\n"):
        f = ln.split()
        if ln == "q":
            stack.append((list(ctm), clip))
        elif ln == "Q" and stack:
            ctm, clip = stack.pop()
        elif ln.endswith(" cm") and len(f) == 7:
            a, b, c, d, e, g = [float(v) for v in f[:6]]
            ctm = [ctm[0]*a, 0.0, 0.0, ctm[3]*d, ctm[0]*e + ctm[4], ctm[3]*g + ctm[5]]
        elif ln.endswith(" re W n") and len(f) == 7:
            x, y, w, h = [float(v) for v in f[:4]]
            clip = (ctm[0]*x + ctm[4], ctm[3]*y + ctm[5], ctm[0]*(x+w) + ctm[4], ctm[3]*(y+h) + ctm[5], x == 0 and y == 0)
        else:
            m = re.search(r"/F(\d+) ([\d.]+) Tf (-?[\d.]+) (-?[\d.]+) Td", ln)
            if m:
                font = (int(m.group(1)), float(m.group(2)))
                pos = (float(m.group(3)), float(m.group(4)))
            elif ln.startswith("BT"):
                pass
            if ") Tj" in ln and "(" in ln:
                text = pdf_string(ln[ln.index("(") + 1:ln.rindex(") Tj")])
                rec = {"fid": font[0], "size": font[1], "x": ctm[0]*pos[0] + ctm[4], "y": ctm[3]*pos[1] + ctm[5], "text": text}
                if clip is not None and clip[4]:
                    rec["box"] = clip[:4]
                    res.append(rec)
                else:
                    outside.append(rec)
    return res, outside

def tod_layout(stem, base, pages):
    import math
    g = load_tod_variants()
    log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
    check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % stem, log) is not None, "%s: no inset is skipped" % stem)
    when = g.EPOCH
    stored = 1234567890
    one = [("date", "%o %A, %Y", "andysans12", when if "timeoday" in stem else stored)]
    if stem in ("inset-timeoday", "inset-writestamp"):
        t = None if stem == "inset-timeoday" else stored
        want = [("date", "%o %A, %Y", "andysans12", t), ("time", "%u:%M %P", "andy12", t), ("cell", "%o %A, %Y", "andysans12", t)]
    elif stem == "inset-timeoday-all":
        want = [(n, f, ft, None) for n, f, ft in g.TIMEODAY]
    elif stem == "inset-writestamp-all":
        want = [(n, f, ft, t) for n, f, ft, t in g.STAMPS]
    elif stem == "timeoday-doc":
        want = [("doc", "%o %A, %Y", "andysans12", None)]
    else:
        want = [("doc", "%o %A, %Y", "andysans12", stored)]
    fonts = pdf_fonts(base + ".pdf")
    recs, outside = [], []
    for st in page_streams(base + ".pdf"):
        r, o = tod_records(st)
        recs += r
        outside += o
    check(len(recs) == len(want), "%s: %d time strings drawn (%d)" % (stem, len(want), len(recs)))
    if len(recs) != len(want):
        return
    nbad = 0
    for (name, fmt, font, st), r in zip(want, recs):
        label = "%s %s" % (stem, name)
        exp = tod_format(fmt, st if st is not None else when)
        bf, size = tod_font(font)
        ok = r["text"] == exp
        check(ok, "%s: the string is %r (%r)" % (label, exp, r["text"]))
        check(fonts.get(r["fid"]) == bf and abs(r["size"] - size) < 0.01, "%s: font %s %d (%s %s)" % (label, bf, size, fonts.get(r["fid"]), r["size"]))
        m = afm_extents(bf)
        if fonts.get(r["fid"]) != bf:
            continue
        sw = sum(m.get(ord(c), (0, 0, 500))[2] for c in r["text"]) * size / 1000.0
        asc, desc = afm_head(bf)
        a = math.ceil(asc * size / 1000.0 - 1e-9)
        h = a + math.ceil(-desc * size / 1000.0 - 1e-9)
        w = math.ceil(sw * 1.1 - 1e-9)
        x0, y0, x1, y1 = r["box"]
        check(abs((x1 - x0) - w) < 0.01 and abs((y1 - y0) - h) < 0.01, "%s: box is %d x %d, the string 1.1 wide and one font high (%.2f x %.2f)" % (label, w, h, x1 - x0, y1 - y0))
        check(abs(r["y"] - (y1 - a)) < 0.01, "%s: the baseline is an ascent (%d) below the box top (%.2f)" % (label, a, y1 - r["y"]))
        check(abs(r["x"] - (x0 + ((x1 - x0) - sw) / 2.0)) < 0.01, "%s: the string is centred in its box" % label)
        lo = min(r["y"] + m.get(ord(c), (-200, 700))[0] * size / 1000.0 for c in r["text"]) if r["text"] else r["y"]
        hi = max(r["y"] + m.get(ord(c), (-200, 700))[1] * size / 1000.0 for c in r["text"]) if r["text"] else r["y"]
        check(lo >= y0 - 1.0 and hi <= y1 + 1.0 and r["x"] >= x0 - 0.01 and r["x"] + sw <= x1 + 0.01, "%s: the ink lies inside the box (%.1f..%.1f in %.1f..%.1f)" % (label, lo, hi, y0, y1))
        check(x0 >= 71.5 and x1 <= 540.5 and y0 >= 71.5 and y1 <= 720.5, "%s: the box lies inside the margins" % label)
        # the text before it on the same line shares its baseline
        if stem not in ("timeoday-doc", "writestamp-doc") and name != "cell":
            same = [o for o in outside if abs(o["y"] - r["y"]) < 0.01 and o["x"] < x0]
            check(len(same) >= 1, "%s: sits on the baseline of the text before it" % label)
            check(all(o["x"] >= x1 - 0.01 or o["x"] + 0.0 < x0 for o in outside if abs(o["y"] - r["y"]) < 0.01), "%s: no other text overlaps its box" % label)
    if stem in ("timeoday-doc", "writestamp-doc"):
        x0, y0, x1, y1 = recs[0]["box"]
        check(abs(x0 - 72) < 0.01 and abs(y1 - 720) < 0.01, "%s: the box is at the top left of the margin box (%.1f, %.1f)" % (stem, x0, y1))
        check(not outside, "%s: nothing else is drawn" % stem)
    check("could not be printed" not in squeeze(" ".join(s[4] for pg in pages for s in pg)), "%s: no placeholder" % stem)
    rc, out, err = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".ps"])
    rc2, out2, err2 = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", base + ".pdf"])
    check(squeeze(strip_extras(out.decode("utf-8", "replace"))) == squeeze(strip_extras(out2.decode("utf-8", "replace"))), "%s: PostScript text equals PDF text" % stem)

def tod_repeat(outdir):
    for stem in ("inset-timeoday", "inset-timeoday-all", "inset-writestamp-all", "timeoday-doc", "writestamp-doc"):
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "tod-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))

def tod_day(outdir):
    """printed a day later: the timeoday shows the new day, the writestamp is unchanged"""
    day = os.path.join(outdir, "repeat-day")
    # (the files carry the printing time as their creation date, so compare what is drawn)
    a = page_streams(os.path.join(outdir, "writestamp-doc.pdf"))
    b = page_streams(os.path.join(day, "writestamp-doc.pdf"))
    check(a == b and len(a) == 1, "tod-day: writestamp-doc.pdf draws the same a day later")
    ta = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", os.path.join(outdir, "writestamp-doc.ps")])[1]
    tb = gs(["-sDEVICE=txtwrite", "-sOutputFile=-", os.path.join(day, "writestamp-doc.ps")])[1]
    check(ta == tb and b"2009" in ta, "tod-day: writestamp-doc.ps shows the same text a day later")
    a = open(os.path.join(outdir, "timeoday-doc.pdf"), "rb").read()
    b = open(os.path.join(day, "timeoday-doc.pdf"), "rb").read()
    check(a != b, "tod-day: timeoday-doc.pdf changes when the printing time does")
    r, o = tod_records(page_streams(os.path.join(day, "timeoday-doc.pdf"))[0])
    check(len(r) == 1 and r[0]["text"] == tod_format("%o %A, %Y", 1700086400), "tod-day: it shows %r (%s)" % (tod_format("%o %A, %Y", 1700086400), [x["text"] for x in r]))

register(TODSTEMS, layout=tod_layout, noracle=True, inset=True)
register_run("tod-repeat", tod_repeat)
register_run("tod-day", tod_day)
