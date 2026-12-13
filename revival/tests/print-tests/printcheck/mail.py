"""Printed mail messages: the text822 wrapper MS_PrintMessage writes, printed as ezprint prints it."""
import html, os
from .core import check, lines_of, register, register_run, squeeze

STEMS = ["mail-plain", "mail-mime", "mail-headers"]

# headers text822 shows in the body, in this order
KEY = {"mail-plain": ["Date", "From", "To", "Subject"],
       "mail-mime": ["Date", "From", "To", "Subject"],
       "mail-headers": ["Date", "From", "To", "Cc", "Subject"]}

# text of the body that must print
BODY = {"mail-plain": ["Are we still on for lunch on Thursday?", "I will bring the draft of the garden plan"],
        "mail-mime": ["Here are the notes from today's meeting.", "[attachment: unnamed (text/html, 235 bytes)]"],
        "mail-headers": ["Count me in for Thursday as well.", "Casey"]}

# minor headers: in the footnote today, after the body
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


def mail_layout(stem, base, pages):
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
    for name in MINOR[stem]:
        at = starting(lines, name)
        check(len(at) >= 1 and all(i > last_body for i in at),
              "%s: the minor header %s prints after the body (in the footnote)" % (stem, name))
    marks = [i for i, l in enumerate(lines) if l[3] == "1" and l[2] < 10]
    check(len(marks) == 2 and first_key < marks[0] < last_body < marks[1] < starting(lines, MINOR[stem][0])[0],
          "%s: one footnote mark in the headers, and the footnote holding the minor headers starts with it" % stem)


def mail_repeat(outdir):
    for stem in STEMS:
        for ext in ("pdf", "ps"):
            a = open(os.path.join(outdir, stem + "." + ext), "rb").read()
            b = open(os.path.join(outdir, "repeat", stem + "." + ext), "rb").read()
            check(a == b, "mail-repeat: %s.%s is byte for byte the same on a second run" % (stem, ext))


# lenient: the footnote mark and the footnote itself sit among the document text
register(STEMS, layout=mail_layout, lenient=True)
register_run("mail-repeat", mail_repeat)
