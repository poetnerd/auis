"""The generic inset layout: raster, image, fig, calculator, zip, table, wide, text, move, tall, mixed.
inset-move's image, shorter than a page, moves to the next page; inset-tall's, taller than a page,
starts under the text on page 1 and is sliced onto page 2."""
import os, re
from .core import (baseline_of, check, images, lines_of, near, page_streams, pdf_images, register, spans, squeeze,
    streams)


CALCSTEMS = {"inset-calc", "calc-doc"}	# the calculator's key text interleaves with the document text: checked in layout, not by equality

# text that comes from inset objects, which the expected file does not hold
INNER = {
    "inset-text": ["Inner words one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty."],
    "inset-table": ["ItemQtyTotalApples1230Pears820Sum2050"],
    "inset-table-cells": ["PictureDrawingNoteAnoprintinsetok"],
    "inset-fig": ["Figure label"],
    "inset-zip": ["Zipboxlabel", "Ellipsenote"],
    "inset-zip-more": ["Nestedwordsinside", "A noprint inset"],
    "inset-mixed": ["Inner text of the mixed document.", "1Note body words nb1 nb2 nb3 nb4 nb5.", ("mixr11", "mixr1")],
}

def inset_layout(stem, base, pages):
    ps = page_streams(base + ".pdf")
    imgs = [images(t) for t in ps]
    check(len(ps) == len(pages), "%s: one content stream per page (%d)" % (stem, len(ps)))
    flat = [i for pg in imgs for i in pg]
    if stem == "inset-raster":
        check(len(pages) == 1 and len(flat) == 1, "inset-raster: one page, one image")
        im = flat[0]
        check(abs((im["bbox"][2] - im["bbox"][0]) - 269) < 2 and abs((im["bbox"][3] - im["bbox"][1]) - 216) < 2,
              "inset-raster: image is 269 x 216 pt at the raster's own size (%.0f x %.0f)" % (im["bbox"][2] - im["bbox"][0], im["bbox"][3] - im["bbox"][1]))
        check(near(im["vis"], im["bbox"]) and im["bbox"][0] >= 71.5 and im["bbox"][2] <= 540.5, "inset-raster: the image lies inside the margins, unclipped")
        b = baseline_of(ps[0], "Raster")
        check(b is not None and abs(im["top"] - b) < 1.5, "inset-raster: the image hangs from the baseline of its line (top %.1f, baseline %s)" % (im["top"], b))
        txt = " ".join(l[3] for l in lines_of(pages[0]))
        check("goes on after the picture" in txt.replace("rear", "text") or "after the" in txt, "inset-raster: text continues after the image")
    elif stem == "inset-image":
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        check(re.search(r"INFO  inset-image\.pdf: \d+ page\(s\), 0 inset\(s\) not printed", log) is not None, "inset-image: no inset is skipped")
        check(len(flat) == 1, "inset-image: one image drawn")
        im = flat[0]
        check(near(im["vis"], im["bbox"]) and im["bbox"][0] >= 71.5 and im["bbox"][2] <= 540.5, "inset-image: the image lies inside the margins, unclipped")
        check(abs((im["bbox"][2] - im["bbox"][0]) - 64) < 2 and abs((im["bbox"][3] - im["bbox"][1]) - 64) < 2, "inset-image: 64 x 64 pixel image prints at 64 x 64 pt")
    elif stem == "inset-fig":
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        check(re.search(r"INFO  inset-fig\.pdf: \d+ page\(s\), 0 inset\(s\) not printed", log) is not None, "inset-fig: no inset is skipped")
        sp = [s for pg in spans(base + ".pdf") for s in pg]
        alltxt = squeeze("".join(s[4] for s in sp))
        check("Figurelabel" in alltxt, "inset-fig: the figure's text is present")
        lab = [s for s in sp if "Figure" in s[4]]
        check(len(lab) >= 1 and all(s[0] >= 71.5 and s[1] <= 540.5 for s in lab), "inset-fig: the figure's text lies inside the margins")
    elif stem in ("inset-calc", "calc-doc"):
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        ncalc = 6 if stem == "inset-calc" else 1
        values = ["95", "-12.5", "0", "3.141593", "1234567890123456774144", "42"] if stem == "inset-calc" else ["1234.5"]
        check(re.search(r"INFO  %s\.pdf: \d+ page\(s\), 0 inset\(s\) not printed" % stem, log) is not None, "%s: no inset is skipped" % stem)
        check(len(pages) == (2 if stem == "inset-calc" else 1), "%s: page count (%d)" % (stem, len(pages)))
        sp = [s for pg in spans(base + ".pdf") for s in pg]
        words = [s[4].strip() for s in sp]
        c = streams(base + ".pdf")
        # every key legend, once per calculator
        for k in ("7", "8", "9", "4", "5", "6", "1", "2", "3", "0", ".", "=", "+", "-", "X", "/", "AC"):
            n = sum(1 for w in words if w == k)
            check(n >= ncalc, "%s: key %r drawn for each calculator (%d seen)" % (stem, k, n))
        for v in values:
            check(v in words, "%s: display value %s is drawn" % (stem, v))
        check(len(re.findall(r"\d+ \d+ \d+ \d+ re\n0 0 0 rg\n0 0 0 RG\n1 w\nS", c)) == 17 * ncalc, "%s: 17 key boxes per calculator" % stem)
        check(len(re.findall(r" c\n", c)) == 8 * ncalc, "%s: the outline and the display have rounded corners" % stem)
        pdfraw = open(base + ".pdf", "rb").read()
        check(b"/BaseFont/Helvetica-Bold" in pdfraw.replace(b" ", b""), "%s: keys and display use Helvetica-Bold" % stem)
        check(set(re.findall(r"/F\d+ (\d+) Tf", c)) >= {"10", "12", "16"}, "%s: digit, display and operator font sizes 10, 12, 16 px" % stem)
        small = [s for s in sp if len(s[4].strip()) < 15]
        check(all(s[0] >= 71.5 and s[1] <= 540.5 for s in small), "%s: all text lies inside the margins" % stem)
        if stem == "inset-calc":
            alltxt = squeeze("".join(s[4] for s in sp))
            check("Beforethecalculators." in alltxt and "Theendofthecalculators." in alltxt and "andtextafterthetable." in alltxt, "inset-calc: the surrounding text is present")
            check("Label" in words and "beside" in words, "inset-calc: the table cells around the calculator print")
            check(c.count("0 0 150 175 re W n") == ncalc, "inset-calc: each calculator clips to its own 150 x 175 box")
        else:
            top = max(s[2] for s in sp)
            check(top <= 720.5, "calc-doc: the calculator starts inside the top margin")
    elif stem == "inset-zip":
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        check(re.search(r"INFO  inset-zip\.pdf: \d+ page\(s\), 0 inset\(s\) not printed", log) is not None, "inset-zip: no inset is skipped")
        sp = [s for pg in spans(base + ".pdf") for s in pg]
        alltxt = squeeze("".join(s[4] for s in sp))
        check("Zipboxlabel" in alltxt and "Ellipsenote" in alltxt, "inset-zip: the zip's captions are present")
        lab = [s for s in sp if "Zipbox" in s[4] or "Ellipse" in s[4]]
        check(len(lab) >= 2 and all(s[0] >= 71.5 and s[1] <= 540.5 for s in lab), "inset-zip: the zip's text lies inside the margins")
        check("could not be printed" not in alltxt, "inset-zip: no placeholder")
    elif stem == "inset-zip-more":
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        check(re.search(r"INFO  inset-zip-more\.pdf: \d+ page\(s\), 1 inset\(s\) not printed", log) is not None, "inset-zip-more: the nested noprint is the one skipped inset")
        sp = [s for pg in spans(base + ".pdf") for s in pg]
        alltxt = squeeze("".join(s[4] for s in sp))
        check("Nestedwordsinside" in alltxt, "inset-zip-more: the nested text prints")
        nt = [s for s in sp if "Nested" in s[4]]
        check(len(nt) >= 1 and all(s[0] >= 71.5 and s[1] <= 540.5 for s in nt), "inset-zip-more: the nested text lies inside the margins")
        c = streams(base + ".pdf")
        check(c.count("[3 2 ] 0 d") == 1, "inset-zip-more: exactly one dashed placeholder (the noprint; both symbols are real shapes)")
        check(len(re.findall(r"\d (?:l|c)\n", c)) >= 8, "inset-zip-more: the symbols draw line/curve segments")
    elif stem == "inset-table":
        log =open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        check(re.search(r"INFO  inset-table\.pdf: \d+ page\(s\), 0 inset\(s\) not printed", log) is not None, "inset-table: no inset is skipped")
        sp = [s for pg in spans(base + ".pdf") for s in pg]
        alltxt = squeeze("".join(s[4] for s in sp))
        for w in ("Item", "Qty", "Total", "Apples", "Pears", "Sum", "12", "30", "20"):
            check(w in alltxt, "inset-table: cell text %r is present" % w)
        check("Sum" in alltxt and "20" in alltxt and "50" in alltxt, "inset-table: the formulas print their values (20, 50)")
        cells = [s for s in sp if s[4].strip() in ("Item", "Total", "Apples")]
        check(all(s[0] >= 71.5 and s[1] <= 540.5 for s in cells), "inset-table: the table lies inside the margins")
    elif stem == "inset-table-cells":
        log = open(os.path.join(os.path.dirname(base), "driver.log"), encoding="latin-1").read()
        check(re.search(r"INFO  inset-table-cells\.pdf: \d+ page\(s\), 1 inset\(s\) not printed", log) is not None, "inset-table-cells: the noprint in a cell is in the document's skipped count")
        sp = [s for pg in spans(base + ".pdf") for s in pg]
        alltxt = squeeze("".join(s[4] for s in sp))
        check("Anoprintinset" in alltxt, "inset-table-cells: the noprint cell draws its placeholder")
        check(len(flat) == 1, "inset-table-cells: one image drawn")
        hd = {s[4].strip(): s for s in sp if s[4].strip() in ("Picture", "Drawing", "Note")}
        im = flat[0]
        check(len(hd) == 3 and im["bbox"][0] >= 71.5 and im["bbox"][2] <= hd["Drawing"][0] + 1, "inset-table-cells: the image lies inside its (first) cell")
    elif stem == "inset-wide":
        check(len(flat) == 1, "inset-wide: one image")
        im = flat[0]
        w = im["bbox"][2] - im["bbox"][0]
        vw = im["vis"][2] - im["vis"][0]
        px = pdf_images(base + ".pdf")
        check(len(px) == 1 and abs(px[0][0] - w) < 1.5 and abs(px[0][1] - (im["bbox"][3] - im["bbox"][1])) < 1.5,
              "inset-wide: one pixel to one point, so the raster is cut at the margin and not scaled (%s px, %.0f pt)" % (px, w))
        check(abs(vw - 468) < 1.5 and abs(im["vis"][0] - 72) < 1, "inset-wide: clipped to the 468 pt line (%.1f at x=%.1f)" % (vw, im["vis"][0]))
        check(abs((im["bbox"][3] - im["bbox"][1]) - 449) < 2, "inset-wide: height unchanged (449)")
    elif stem == "inset-text":
        txt = squeeze(" ".join(l[3] for p in pages for l in lines_of(p)))
        check(txt.count("Innerwordsonetwo") == 1 and txt.count("nineteentwenty.") == 1, "inset-text: the inner text prints once")
        inner = [l for p in pages for l in lines_of(p) if l[3].startswith("Inner words")]
        check(len(inner) == 1 and inner[0][1] >= 71.5 and inner[0][2] <= 540.5, "inset-text: the inner text lies inside the margins")
        check(len(flat) == 0, "inset-text: no images")
    elif stem == "inset-move":
        check(len(pages) == 2 and len(imgs[0]) == 0 and len(imgs[1]) == 1, "inset-move: the image is on page 2, none on page 1 (%d pages)" % len(pages))
        im = imgs[1][0]
        check(abs(im["top"] - 720) < 15 and near(im["vis"], im["bbox"]), "inset-move: it starts at the top of page 2 (top %.1f)" % im["top"])
        t1 = " ".join(l[3] for l in lines_of(pages[0]))
        t2 = " ".join(l[3] for l in lines_of(pages[1]))
        check("paragraph 18" in t1 and "post" in t2, "inset-move: the text before stays on page 1, the text after follows the image")
    elif stem == "inset-tall":
        # taller than a page: it starts on page 1 under the text and is sliced on
        counts = [len(x) for x in imgs]
        check(len(pages) == 2 and counts == [1, 1], "inset-tall: the image starts on page 1 under the text and runs onto page 2 (%s)" % counts)
        if counts != [1, 1]:
            return
        v1, v2 = imgs[0][0], imgs[1][0]
        h1 = v1["vis"][3] - v1["vis"][1]
        h2 = v2["vis"][3] - v2["vis"][1]
        check(abs(h1 + h2 - 1033) < 2, "inset-tall: the slices add up to the whole image (%.0f + %.0f)" % (h1, h2))
        px = pdf_images(base + ".pdf")
        rows = sum(p[1] for p in px)
        check(len(px) == 2 and 449 <= rows <= 452, "inset-tall: the two slices carry all 449 raster rows (%s)" % px)
        text1 = [l for l in lines_of(pages[0]) if "before the tall" in l[3]]
        check(text1 and abs(v1["vis"][1] - 72) < 1 and 680 < v1["vis"][3] < 700,
              "inset-tall: the first slice starts just under the text and fills the column down to the bottom margin (%.1f)" % v1["vis"][3])
        check(abs(v2["vis"][3] - 720) < 1, "inset-tall: the second slice starts at the top of page 2")
        t2 = " ".join(l[3] for l in lines_of(pages[1]))
        check("after the tall" in t2, "inset-tall: the text after it follows on page 2")
    elif stem == "inset-mixed":
        check(len(flat) == 2, "inset-mixed: two rasters drawn (body and note) (%d)" % len(flat))
        txt = squeeze(" ".join(l[3] for p in pages for l in lines_of(p)))
        check(txt.count("Anoprintinsetcouldnotbeprinted") == 1, "inset-mixed: the noprint inset is the one placeholder")
        check(txt.count("Innertextofthemixeddocument.") == 1, "inset-mixed: the embedded text prints once")
        check(txt.count("nb1nb2nb3") == 1 and txt.count("nb4nb5") == 1, "inset-mixed: the note body prints once, with its raster between")
        check(re.search(r"145 0 m\s+0 91 l\s+S", "\n".join(ps)) is not None, "inset-mixed: the nullview draws its 145 x 91 diagonal")
        notes = [i for i in flat if i["bbox"][3] < 300]
        check(len(notes) == 1, "inset-mixed: the note's raster is below the text, with the notes")

INSET_STEMS = {"inset-zip", "inset-zip-more", "inset-raster", "inset-wide", "inset-text", "inset-move", "inset-tall",
               "inset-mixed", "inset-image", "inset-fig", "inset-table", "inset-table-cells", "inset-calc", "calc-doc"}
register(INSET_STEMS, layout=inset_layout, inner=INNER)
register(CALCSTEMS, noracle=True)
