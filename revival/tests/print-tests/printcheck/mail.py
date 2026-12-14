"""Printed mail messages: the text822 wrapper MS_PrintMessage writes, printed as ezprint prints it.
mail-tallhtml's HTML body, one inset taller than a page, starts on page 1 under the headers.
mail-minors and mail-smalltype print the messages again with the minor headers on, as a footnote
and (UseFootnote off) in small type above the key headers.
The ezprint-* runs check run-ezprinttest's output: Print All as one job, and sendmessage Preview."""
import html, os, re
from .core import check, gs, lines_of, register, register_run, spans, squeeze

STEMS = ["mail-plain", "mail-mime", "mail-headers"]

# headers text822 shows in the body, in this order
KEY = {"mail-plain": ["Date", "From", "To", "Subject"],
       "mail-mime": ["Date", "From", "To", "Subject"],
       "mail-headers": ["Date", "From", "To", "Cc", "Subject"]}

# text of the body that must print
BODY = {"mail-plain": ["Are we still on for lunch on Thursday?", "I will bring the draft of the garden plan"],
        "mail-mime": ["Here are the notes from today's meeting.", "[attachment: unnamed (text/html, 235 bytes)]"],
        "mail-headers": ["Count me in for Thursday as well.", "Casey"]}

# minor headers: off by default; with PrintMinorHeaders they are in the footnote, after the body
MINOR = {"mail-plain": ["Printed-For", "Printed-From", "Printed-Date", "Received", "Message-ID", "MIME-Version",
                        "Content-Type"],
         "mail-mime": ["Printed-For", "Printed-From", "Printed-Date", "Received", "Message-ID", "MIME-Version",
                       "Content-Type"],
         "mail-headers": ["Printed-For", "Printed-From", "Printed-Date", "Return-Path", "DKIM-Signature",
                          "Message-ID", "In-Reply-To", "References", "Reply-To", "X-Mailer", "X-Priority",
                          "List-Id", "List-Unsubscribe", "Organization", "MIME-Version", "Content-Type",
                          "Content-Transfer-Encoding"]}


def mail_lines(pages):
    """(page, y, size, squeezed text) of every printed line, in reading order"""
    res = []
    for pn, page in enumerate(pages):
        sizes = {}
        for x0, x1, y, size, t in page:
            sizes.setdefault(round(y, 1), []).append(size)
        for y, x0, x1, t in lines_of(page):
            res.append((pn, y, max(sizes[round(y, 1)]), squeeze(html.unescape(t))))
    return res


def starting(lines, name):
    return [i for i, l in enumerate(lines) if l[3].startswith(name + ":")]


def mail_layout(stem, base, pages, minors=False):
    """minors False: the defaults (key headers only); True: PrintMinorHeaders is on"""
    lines = mail_lines(pages)
    text = "".join(l[3] for l in lines)
    for name in KEY[stem]:
        check(len(starting(lines, name)) == 1, "%s: the %s header prints once" % (stem, name))
    keys = [starting(lines, name) for name in KEY[stem]]
    check(all(keys) and [k[0] for k in keys] == sorted(k[0] for k in keys),
          "%s: the key headers print in the order %s" % (stem, ", ".join(KEY[stem])))
    for phrase in BODY[stem]:
        check(squeeze(phrase) in text, "%s: the body text %r prints" % (stem, phrase))
    body = [i for i, l in enumerate(lines) if any(l[3].startswith(squeeze(p)) for p in BODY[stem])]
    last_body = max(body) if body else len(lines)
    first_key = keys[0][0] if keys[0] else 0
    if not minors:
        for name in MINOR[stem]:
            check(not starting(lines, name), "%s: the minor header %s does not print" % (stem, name))
        check(not [i for i, l in enumerate(lines) if l[3] == "1" and l[2] < 10],
              "%s: no footnote mark and no footnote" % stem)
        check("Printed-" not in text, "%s: no Printed-For, Printed-From or Printed-Date line prints" % stem)
        return
    for name in MINOR[stem]:
        at = starting(lines, name)
        check(len(at) >= 1 and all(i > last_body for i in at),
              "%s: the minor header %s prints after the body (in the footnote)" % (stem, name))
    marks = [i for i, l in enumerate(lines) if l[3] == "1" and l[2] < 10]
    check(len(marks) == 2 and first_key < marks[0] < last_body < marks[1] < starting(lines, MINOR[stem][0])[0],
          "%s: one footnote mark in the headers, and the footnote holding the minor headers starts with it" % stem)


def mail_minors(outdir):
    """the same messages with *.PrintMinorHeaders: yes in the preferences"""
    d = os.path.join(outdir, "minors")
    for stem in STEMS:
        pdf = os.path.join(d, stem + ".pdf")
        check(os.path.exists(pdf), "mail-minors: %s.pdf was written" % stem)
        if os.path.exists(pdf):
            mail_layout(stem, None, spans(pdf), minors=True)
    pdf = os.path.join(d, TALL + ".pdf")
    check(os.path.exists(pdf), "mail-minors: %s.pdf was written" % TALL)
    if os.path.exists(pdf):
        tall_layout(TALL + " (minors)", None, spans(pdf), minors=True)


def mail_smalltype(outdir):
    """PrintMinorHeaders on and UseFootnote off: the minor headers print in small type above the key ones"""
    d = os.path.join(outdir, "smalltype")
    for stem in STEMS + [TALL]:
        pdf = os.path.join(d, stem + ".pdf")
        check(os.path.exists(pdf), "mail-smalltype: %s.pdf was written" % stem)
        if not os.path.exists(pdf):
            continue
        lines = smalltype_layout("mail-smalltype: " + stem, stem, spans(pdf))
        if stem == TALL:
            tall_starts(stem + " (smalltype)", lines)


def smalltype_layout(name, stem, pages):
    """minor headers once each, in small type above the key headers, no footnote"""
    lines = mail_lines(pages)
    keys = [starting(lines, k) for k in KEY[stem]]
    check(all(len(k) == 1 for k in keys), "%s: each key header prints once" % name)
    first_key = min(k[0] for k in keys) if all(keys) else 0
    for minor in MINOR[stem]:
        at = starting(lines, minor)
        check(len(at) == 1 and at[0] < first_key and lines[at[0]][2] < 10,
              "%s: the minor header %s prints once, in small type, above the key headers" % (name, minor))
    check(all(lines[k[0]][2] >= 11 for k in keys if k), "%s: the key headers print at full size" % name)
    check(not [l for l in lines if l[3] == "1" and l[2] < 10], "%s: no footnote mark and no footnote" % name)
    return lines


def ezprint_allheaders(outdir):
    """Preview of mail-headers through MS_PrintMessage with and without AMS_PRINT_ALLHEADERS"""
    for run, form in (("msg-allheaders", "footnote"), ("msg-allheaders-small", "small"), ("msg-keyheaders", "keys")):
        d = os.path.join(outdir, run)
        check(log_lines(d, "drv.log") == ["mail-headers rc=0 ezprint-runs=1"],
              "%s: ezprint ran once (%s)" % (run, log_lines(d, "drv.log")))
        pdf = one_file(d, "preview-")
        if not pdf:
            continue
        pages = spans(pdf)
        text = "".join(l[3] for l in mail_lines(pages))
        if form == "footnote":
            mail_layout("mail-headers", None, pages, minors=True)
            check("X-Andrew-Text822Mode" not in text, "%s: the mode line itself does not print" % run)
        elif form == "small":
            smalltype_layout(run, "mail-headers", pages)
            check("X-Andrew-Text822Mode" not in text, "%s: the mode line itself does not print" % run)
        else:
            mail_layout("mail-headers", None, pages)


# A text/html body that renders as one inset taller than a page (an outer
# table row with a gray side cell holding a long inner table): it starts on
# page 1 under the headers and continues onto page 2.
TALL = "mail-tallhtml"
KEY[TALL] = ["Date", "From", "To", "Subject"]
MINOR[TALL] = ["Printed-For", "Printed-From", "Printed-Date", "Received", "Message-ID", "MIME-Version",
               "Content-Type", "Content-Transfer-Encoding"]


def tall_starts(name, lines):
    subj = starting(lines, "Subject")
    first = [i for i, l in enumerate(lines) if l[3].startswith(squeeze("Item 1."))]
    last = [i for i, l in enumerate(lines) if l[3].startswith(squeeze("Item 30."))]
    check(subj and first and lines[first[0]][0] == 0 and first[0] > subj[0],
          "%s: the body's first line prints on page 1, below the headers (%s)"
          % (name, "page %d" % (lines[first[0]][0] + 1) if first else "missing"))
    check(last and lines[last[-1]][0] >= 1, "%s: the body goes on to page 2 and its last line prints" % name)


def tall_layout(stem, base, pages, minors=False):
    lines = mail_lines(pages)
    for name in KEY[TALL]:
        check(len(starting(lines, name)) == 1, "%s: the %s header prints once" % (stem, name))
    tall_starts(stem, lines)
    if not minors:
        check("Printed-" not in "".join(l[3] for l in lines), "%s: no minor header prints" % stem)
        return
    marks = [i for i, l in enumerate(lines) if l[3] == "1" and l[2] < 10]
    rcv = starting(lines, "Received")
    first = [i for i, l in enumerate(lines) if l[3].startswith(squeeze("Item 1."))]
    check(len(marks) == 2 and rcv and first and lines[marks[1]][0] == 0 and lines[rcv[0]][0] == 0
          and first[0] < marks[1],
          "%s: the footnote with the minor headers is at the foot of page 1, below the start of the body" % stem)


def mail_repeat(outdir):
    for stem in STEMS:
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "mail-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))


# --- ezprint runs (run-ezprinttest): Print All as one job, and sendmessage Preview

SUBJECT = {"mail-plain": "Lunch on Thursday", "mail-mime": "Meeting notes and agenda",
           "mail-headers": "Re: Lunch on Thursday"}


def one_file(d, prefix):
    found = sorted(f for f in os.listdir(d) if f.startswith(prefix) and f.endswith(".pdf"))
    check(len(found) == 1, "%s: the command got one PDF (%s)" % (os.path.basename(d), " ".join(found) or "none"))
    return os.path.join(d, found[0]) if found else None


def log_lines(d, name):
    p = os.path.join(d, name)
    return open(p, encoding="latin-1").read().splitlines() if os.path.exists(p) else []


def sections(pages):
    """split a job's pages where the page-number footer restarts at 1"""
    nums = []
    for page in pages:
        foot = [t for y, x0, x1, t in lines_of(page) if re.fullmatch(r"-\d+-", squeeze(t))]
        nums.append(int(squeeze(foot[0])[1:-1]) if foot else None)
    starts = [i for i, n in enumerate(nums) if n == 1]
    bounds = starts + [len(pages)]
    return nums, [pages[bounds[k]:bounds[k + 1]] for k in range(len(starts))], starts


def check_job(name, pdf, stems):
    rc, out, err = gs(["-sDEVICE=nullpage", pdf])
    check(rc == 0 and not err.strip(), "%s: gs accepts the job's PDF with no warnings" % name)
    pages = spans(pdf)
    nums, secs, starts = sections(pages)
    check(None not in nums, "%s: every page has a page-number footer (%s)" % (name, nums))
    check(len(secs) == len(stems) and starts[:1] == [0],
          "%s: %d messages, each numbering its pages from 1 (%d pages: %s)" % (name, len(stems), len(pages), nums))
    check(all(nums[s:s + len(sec)] == list(range(1, len(sec) + 1)) for s, sec in zip(starts, secs)),
          "%s: each message numbers its pages 1, 2, ... in order" % name)
    for k, (stem, sec) in enumerate(zip(stems, secs)):
        first = mail_lines([sec[0]])
        check(first and first[0][3].startswith("Date:"),
              "%s: message %d (%s) starts at the top of a new page with its Date header" % (name, k + 1, stem))
        check(any(l[3].startswith(squeeze("Subject: " + SUBJECT[stem])) for l in first),
              "%s: message %d's Subject %r is on the first page of its section" % (name, k + 1, SUBJECT[stem]))
        if k > 0:
            prev = "".join(l[3] for l in first)
            check(squeeze(BODY[stems[k - 1]][0]) not in prev and squeeze(SUBJECT[stems[k - 1]]) + "1" not in prev,
                  "%s: no text of message %d is on message %d's first page" % (name, k, k + 1))
        mail_layout(stem, None, sec)


def ezprint_job(outdir):
    d = os.path.join(outdir, "job")
    pdf = one_file(d, "printed-")
    check(log_lines(d, "cmd.log") == ["print PRINTER=testq LPDEST=testq"],
          "job: the print command ran once, for printer testq, and no stub was called (%s)" % log_lines(d, "cmd.log"))
    check(os.listdir(os.path.join(d, "q")) == [], "job: -z deleted all three queue files")
    check(set(log_lines(d, "tmp-after")) <= set(log_lines(d, "tmp-before")), "job: no job PDF is left in /tmp")
    if pdf:
        check_job("job", pdf, STEMS)


def ezprint_errors(outdir):
    d = os.path.join(outdir, "errors")
    q = os.path.join(d, "q")
    log = "\n".join(log_lines(d, "ezprint.log"))
    pdf = one_file(d, "printed-")
    check(len([l for l in log_lines(d, "cmd.log") if l.startswith("print ")]) == 1 and
          not [l for l in log_lines(d, "cmd.log") if "STUB" in l], "errors: the print command ran once, no stub called")
    check("Can't open " + os.path.join(q, ".MS.ToPrint.4243.2") in log, "errors: the missing file is reported")
    check(".MS.ToPrint.4243.3 is not a readable document" in log and
          "Print request for " + os.path.join(q, ".MS.ToPrint.4243.3") + " apparently failed." in log,
          "errors: the unreadable file is reported as not printed")
    check(sorted(os.listdir(q)) == ["PrintErr.1"], "errors: the unreadable file was renamed PrintErr.1, the others deleted (%s)"
          % sorted(os.listdir(q)))
    if os.path.exists(os.path.join(q, "PrintErr.1")):
        check(open(os.path.join(q, "PrintErr.1"), encoding="latin-1").read().startswith("\\begindata{raster"),
              "errors: PrintErr.1 holds the unreadable file")
    if pdf:
        check_job("errors", pdf, ["mail-plain", "mail-headers"])


def font_spans(pdf):
    """(y, font, size, text) of every word gs finds, in page order"""
    rc, out, err = gs(["-sDEVICE=txtwrite", "-dTextFormat=0", "-sOutputFile=-", pdf])
    return [(float(m.group(1)), m.group(2), float(m.group(3)), html.unescape("".join(re.findall(r'c="(.*?)"', m.group(4)))))
            for m in re.finditer(r'<span bbox="[\d.]+ [\d.]+ [\d.]+ ([\d.]+)" font="([^"]*)" size="([\d.]+)">(.*?)</span>',
                                 out.decode("latin-1"), re.S)]


def preview_formatted(name, pdf):
    lines = mail_lines(spans(pdf))
    text = "".join(l[3] for l in lines)
    to, subj = starting(lines, "To"), starting(lines, "Subject")
    body = [i for i, l in enumerate(lines) if l[3].startswith("Robin,")]
    check(to and subj and body and lines[to[0]][3] == squeeze("To: Robin Sample <robin@example.com>") and
          lines[subj[0]][3] == squeeze("Subject: Garden bed sizes") and to[0] < subj[0] < body[0],
          "%s: To and Subject print as headers, before the body" % name)
    check("Printed-" not in text and not starting(lines, "Received") and not starting(lines, "Message-ID"),
          "%s: no minor header and no Printed-* line prints" % name)
    check("\\" not in text and "begindata" not in text and "eqview" not in text,
          "%s: the body is rendered, no datastream markup prints" % name)
    check(squeeze("The round bed by the gate needs a radius that fits") in text and
          squeeze("and the path must stay clear.") in text and "Pat" in text, "%s: the body text prints" % name)
    words = font_spans(pdf)
    font = {t: f for y, f, s, t in words}
    check(font.get("round", "").endswith("-Bold") and font.get("bed") == "Times-Roman",
          "%s: \\bold{round} prints in a bold font (%s)" % (name, font.get("round")))
    check(font.get("clear", "").endswith("-Italic"), "%s: \\italic{clear} prints in an italic font (%s)" % (name, font.get("clear")))
    fits = [y for y, f, s, t in words if t == "fits"]
    eq = [(f, s, t) for y, f, s, t in words if fits and abs(y - fits[0]) < 8 and t in ("x", "y", "r", "2", "+", "=")]
    check([t for f, s, t in eq] == ["x", "2", "+", "y", "2", "=", "r", "2"] and
          all(s < 12 for f, s, t in eq if t == "2") and any(f == "Symbol" for f, s, t in eq),
          "%s: the eq inset is drawn in the line: x, y, r with smaller superscript 2s, Symbol + and = (%s)" % (name, eq))


def ezprint_preview(outdir):
    for kind in ("formatted", "raw", "unscribed"):
        name = "preview-" + kind
        d = os.path.join(outdir, name)
        pdf = one_file(d, "preview-")
        cmds = log_lines(d, "cmd.log")
        check(len(cmds) == 1 and cmds[0].startswith("preview /tmp/MSdraft" + kind + "."),
              "%s: the preview command ran once (%s)" % (name, cmds))
        check(not os.path.exists(os.path.join(d, "MSdraft" + kind)) and os.path.exists(os.path.join(d, "keep")),
              "%s: -z deleted the draft and nothing else" % name)
        if len(cmds) == 1:
            check(os.path.exists(cmds[0].split(" ", 1)[1]), "%s: the PDF the viewer was given is still there" % name)
        if not pdf:
            continue
        rc, out, err = gs(["-sDEVICE=nullpage", pdf])
        check(rc == 0 and not err.strip(), "%s: gs accepts the preview PDF with no warnings" % name)
        if kind == "formatted":
            preview_formatted(name, pdf)
            continue
        text ="".join(l[3] for l in mail_lines(spans(pdf)))
        check(squeeze("Subject: Garden plan draft") in text and squeeze("Here is the") in text and
              squeeze("of the garden plan.") in text, "%s: the draft's headers and body print" % name)
        if kind == "raw":
            check(squeeze("\\bold{draft}") in text and squeeze("\\begindata{text,1700000100}") in text,
                  "preview-raw: the formatting prints as raw datastream, as the menu choice says")
        else:
            check("\\" not in text and squeeze("Here is the draft of") in text,
                  "preview-unscribed: plain text, no formatting codes")


def ezprint_msgpreview(outdir):
    """messages' Preview / Preview All through MS_PrintMessage's queue (msprintdrv)"""
    want_drv = {"msg-preview-one": ["mail-plain rc=0 ezprint-runs=1"],
                "msg-preview-marked": ["mail-plain rc=0 ezprint-runs=0", "mail-mime rc=0 ezprint-runs=0",
                                       "mail-headers rc=0 ezprint-runs=1"],
                "msg-mixed": ["mail-headers rc=0 ezprint-runs=0", "mail-plain rc=0 ezprint-runs=1",
                              "run rc=0 ezprint-runs=1"],
                "msg-preview-fail": ["mail-plain rc=0 ezprint-runs=0", "mail-headers rc=0 ezprint-runs=1"]}
    viewer = "/tmp/Messages_You_Wanted_To_Preview."
    for name, drv in want_drv.items():
        d = os.path.join(outdir, name)
        cmds = log_lines(d, "cmd.log")
        q = sorted(os.listdir(os.path.join(d, "q")))
        check(log_lines(d, "drv.log") == drv,
              "%s: ezprint ran only when the queue code should run it (%s)" % (name, log_lines(d, "drv.log")))
        check(not [c for c in cmds if c.startswith("print") or "STUB" in c or "troff" in c] or name == "msg-mixed",
              "%s: nothing reached the print command, troff or a stub (%s)" % (name, cmds))
        printed = [f for f in os.listdir(d) if f.startswith("printed-")]
        if name == "msg-preview-fail":
            check(len(cmds) == 1 and cmds[0].startswith("preview-failed " + viewer),
                  "%s: the failing preview command ran once (%s)" % (name, cmds))
            check(not printed and not [f for f in os.listdir(d) if f.startswith("preview-")],
                  "%s: no PDF was printed or previewed" % name)
            check(q == ["PrintErr.1", "PrintErr.2"], "%s: both queue files were renamed PrintErr.N, as a failed print's are (%s)"
                  % (name, q))
            log = "\n".join(log_lines(d, "ezprint.log"))
            check("apparently failed" in log, "%s: ezprint reported the failure" % name)
            continue
        pdf = one_file(d, "preview-")
        check(q == [], "%s: the queue files were deleted (%s)" % (name, q))
        if name == "msg-mixed":
            waiting = log_lines(d, "q-after-preview")
            check(len(waiting) == 1 and waiting[0].startswith(".MS.ToPrint."),
                  "msg-mixed: the queued print waited through the preview (%s)" % waiting)
            check(len(cmds) == 2 and cmds[0].startswith("preview " + viewer) and cmds[1] == "print PRINTER=testq LPDEST=testq",
                  "msg-mixed: the preview command ran once, then the print command once for printer testq (%s)" % cmds)
            check(len(printed) == 1, "msg-mixed: the print command got one PDF (%s)" % printed)
            if printed:
                check_job("msg-mixed print", os.path.join(d, printed[0]), ["mail-headers"])
            stems = ["mail-plain"]
        else:
            check(len(cmds) == 1 and cmds[0].startswith("preview " + viewer),
                  "%s: the preview command ran once (%s)" % (name, cmds))
            check(not printed, "%s: the print command got no PDF" % name)
            stems = STEMS if name == "msg-preview-marked" else ["mail-plain"]
        if pdf:
            check_job(name, pdf, stems)


# lenient: the footnote mark and the footnote itself sit among the document text

def ezprint_ez2pdf(outdir):
    d = os.path.join(outdir, "ez2pdf")
    pdf = os.path.join(d, "doc.pdf")
    check(log_lines(d, "ez2pdf.log") == [], "ez2pdf: ran silently with exit 0 (%s)" % log_lines(d, "ez2pdf.log"))
    check(os.path.exists(pdf), "ez2pdf: doc.ez gave doc.pdf beside it")
    check(not os.path.exists(os.path.join(d, "cmd.log")), "ez2pdf: the preferences' print and preview commands did not run")
    if not os.path.exists(pdf):
        return
    rc, out, err = gs(["-sDEVICE=nullpage", pdf])
    check(rc == 0 and not err.strip(), "ez2pdf: gs accepts the PDF with no warnings")
    text = "".join(l[3] for l in mail_lines(spans(pdf)))
    check(squeeze(SUBJECT["mail-plain"]) in text, "ez2pdf: the document's text prints")

register(STEMS, layout=mail_layout, lenient=True)
# the body is drawn by the HTML inset, so it is not in the .expected text
register([TALL], layout=tall_layout, noracle=True)
register_run("mail-repeat", mail_repeat)
register_run("mail-minors", mail_minors)
register_run("mail-smalltype", mail_smalltype)
register_run("ezprint-job", ezprint_job)
register_run("ezprint-errors", ezprint_errors)
register_run("ezprint-preview", ezprint_preview)
register_run("ezprint-msgpreview", ezprint_msgpreview)
register_run("ezprint-ez2pdf", ezprint_ez2pdf)
register_run("ezprint-allheaders", ezprint_allheaders)
