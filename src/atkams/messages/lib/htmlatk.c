/* ********************************************************************** *\
 *         Copyright IBM Corporation 1988,1991 - All Rights Reserved      *
 *        For full copyright information see:'andrew/config/COPYRITE'     *
\* ********************************************************************** */

/*
	$Disclaimer:
 * Permission to use, copy, modify, and distribute this software and its
 * documentation for any purpose is hereby granted without fee,
 * provided that the above copyright notice appear in all copies and that
 * both that copyright notice, this permission notice, and the following
 * disclaimer appear in supporting documentation, and that the names of
 * IBM, Carnegie Mellon University, and other copyright holders, not be
 * used in advertising or publicity pertaining to distribution of the software
 * without specific, written prior permission.
 *
 * IBM, CARNEGIE MELLON UNIVERSITY, AND THE OTHER COPYRIGHT HOLDERS
 * DISCLAIM ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING
 * ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS.  IN NO EVENT
 * SHALL IBM, CARNEGIE MELLON UNIVERSITY, OR ANY OTHER COPYRIGHT HOLDER
 * BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY
 * DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
 * WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS
 * ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE
 * OF THIS SOFTWARE.
 *  $
*/

/*
	htmlatk.c -- see htmlatk.h for the API and the rendering-decision
		     log (style composition via nested environments, style
		     reuse vs. per-link copies, table-cell scoping, bounded
		     table-nesting recursion, resolver ownership, popen
		     safety). ANSI C (C89 prototypes) throughout, no scanf/
		     sscanf/fscanf anywhere.

	The general (non-table) walk mirrors htmltext.c's iterative pre/
	post-order structure exactly (explicit heap-allocated work stack,
	PRE items pushed before a POST item and before children, so no C
	recursion) -- see htmltext.c's own file header comment. It differs
	from htmltext.c in what each visit *does*: instead of appending
	bytes to a scratch buffer, PRE/POST actions insert real characters
	into the caller's struct text via text_AlwaysInsertCharacters, and
	open/close real environment_InsertStyle() spans. Table-building
	(RenderTableAsLset / BuildLsetGrid below) is a separate, self-
	contained piece of code the main walk detours into at a <table>
	PRE action -- see htmlatk.h's own note on why *that* part uses
	ordinary bounded C recursion instead of an explicit stack.

	NOTE 2026-08-16: tables used to route to one of two constructions
	(table/spread, or lset) depending on whether they used colspan/
	rowspan -- that hybrid is gone. Every table now builds via lset,
	including colspan tables (a colspan cell is just a wider-weighted
	leaf in its row's own independent split chain -- see
	BuildLsetGrid's own comment for the full design and why it doesn't
	need table/spread's shared-grid model at all). See htmlatk.h's
	judgment-call log for the design discussion this replaced.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>	/* strcasecmp */
#include <ctype.h>
#include <stdarg.h>
#include <fcntl.h>
#include <unistd.h>

#include <andrewos.h>
#include <class.h>
#include <text.ih>
#include <textv.ih>
#include <envrment.ih>
#include <environ.ih>
#include <style.ih>
#include <fontdesc.ih>
#include <dataobj.ih>
#include <image.ih>
#include <png.ih>
#include <gif.ih>
#include <htmlimg.ih>
#include <lset.ih>
#include <lsetv.ih>
#include <viewref.ih>
#include <message.ih>
#include <im.ih>

#include <htmlpart.h>
#include "htmlatk.h"

/* ==================================================================== *
 * Small reusable primitives
 * ==================================================================== */

static char *dupstr(const char *s)
{
    char *r;
    if (!s) return NULL;
    r = (char *) malloc(strlen(s) + 1);
    if (r) strcpy(r, s);
    return r;
}

/* Case-insensitive substring test -- used to interpret style="..."
   property values (font-weight/font-style/text-decoration), which
   htmlpart.c preserves verbatim (only the property *name* is matched
   case-insensitively at parse time, see htmlpart.c's filter_style()),
   so "Bold", "BOLD", "bold" must all be recognized here. */
static int value_contains_ci(const char *hay, const char *needle)
{
    size_t hlen, nlen, i;
    if (!hay) return 0;
    hlen = strlen(hay);
    nlen = strlen(needle);
    if (nlen == 0 || hlen < nlen) return 0;
    for (i = 0; i + nlen <= hlen; ++i) {
        if (strncasecmp(hay + i, needle, nlen) == 0) return 1;
    }
    return 0;
}

/* Parses a decimal opaque attribute value (colspan/rowspan/font size --
   htmlpart.c hands these back unparsed, see htmlpart.h) per this
   tree's scanf-ban policy (strtol, not sscanf/atoi). Returns deflt for
   a missing/unparseable/non-positive value. maxval clamps against a
   degenerate/hostile value (e.g. colspan="999999999") -- a narrower,
   different judgment call than the size/depth cap the design doc
   rejects for genuine deep nesting: nothing about real HTML mail
   needs a four-thousand-column table, unlike 28 levels of nested
   layout tables, which is a real, legitimate pattern (see
   htmlatk.h/the design doc). */
static long ParsePositiveInt(const char *s, long deflt, long maxval)
{
    long v;
    char *end;
    if (!s || !*s) return deflt;
    v = strtol(s, &end, 10);
    if (end == s || v <= 0) return deflt;
    if (v > maxval) v = maxval;
    return v;
}

/* Like ParsePositiveInt, but for a width="..." attribute specifically
   -- unlike colspan/rowspan/font-size (ParsePositiveInt's other
   callers), a trailing '%' is extremely common on width and
   ParsePositiveInt's strtol-based parse doesn't notice trailing
   garbage at all (strtol("100%", &end, 10) happily returns 100 with
   end pointing at '%', which ParsePositiveInt never checks). Resolving
   a genuine percentage needs a container width not available at
   construction time -- same reasoning the old, since-removed
   ParseWidthPixels used (see this file's Table-strategy design-doc
   history) -- so this REJECTS (returns 0) anything with trailing
   content other than nothing or "px", rather than silently
   misreading "100%" as 100 pixels. */
static long ParseFixedPixelWidth(const char *s)
{
    long v;
    char *end;
    if (!s || !*s) return 0;
    v = strtol(s, &end, 10);
    if (end == s || v <= 0) return 0;
    if (*end != '\0' && strcmp(end, "px") != 0) return 0;
    if (v > 100000) v = 100000;
    return v;
}

/* Parses a CSS font-size value ("20px", "15pt", "20", ...) into a
   point size for style_SetFontSize -- see FontSizeStyleFor's own
   comment on why that classprocedure's Operand is points, not pixels
   (the legacy <font size="N"> table it already feeds, { 8, 10, 12,
   14, 18, 24, 32 }, is unmistakably a point scale). "px" is converted
   via the standard CSS reference (96px = 72pt, i.e. 1px = 0.75pt);
   "pt" (and no unit at all -- a handful of real fixtures declare a
   bare number, technically invalid CSS but unambiguous enough to
   accept the same way ParseFixedPixelWidth accepts a bare width) are
   taken as already being points. Returns 0 (not usable) for anything
   else -- "smaller"/"larger" are handled by the caller instead, via
   RelativeFontSizeStyleFor (they aren't a size this function could
   even return: ATK's own style_PreviousFontSize basis makes them
   genuinely relative to whatever's ambient, not a fixed point value
   this function's ConstantFontSize-shaped return could express). What
   IS still unhandled here: "em"/"%" (relative to a base size this
   renderer has no notion of tracking through nested elements -- unlike
   smaller/larger, CSS defines these as a multiplier, not a fixed
   delta, and ATK's relative basis only offers the latter) and the
   absolute size keywords (small, medium, large, x-large, ...) --
   guessing any of these wrong would be worse than falling back to
   whatever size the surrounding text already has, so this deliberately
   doesn't try. Clamped to a sane 4-96pt range so a
   malformed or malicious value (an absurd font-size seen live would
   otherwise ask X for a huge/zero font and either fail oddly or
   visually blow out the whole layout) can't do anything worse than
   render at the clamp boundary. */
static long ParseCssFontSizePoints(const char *s)
{
    double v;
    char *end;
    long pt;
    if (!s || !*s) return 0;
    v = strtod(s, &end);
    if (end == s || v <= 0) return 0;
    while (*end == ' ') ++end;
    if (strcasecmp(end, "px") == 0) pt = (long) (v * 0.75 + 0.5);
    else if (strcasecmp(end, "pt") == 0 || *end == '\0') pt = (long) (v + 0.5);
    else return 0;
    if (pt < 4) pt = 4;
    if (pt > 96) pt = 96;
    return pt;
}

/* Generic growable pointer vector, reused for row-collection and
   subtree scans below -- same "best-effort, drop rather than abort on
   OOM" policy as htmlpart.c/htmltext.c's own growable buffers. */
struct nodevec { const struct htmlnode **items; long count, cap; };

static void nodevec_init(struct nodevec *v) { v->items = NULL; v->count = 0; v->cap = 0; }

static void nodevec_push(struct nodevec *v, const struct htmlnode *n)
{
    if (v->count >= v->cap) {
        long ncap = v->cap ? v->cap * 2 : 32;
        const struct htmlnode **ni = (const struct htmlnode **) realloc((void *) v->items, ncap * sizeof(*ni));
        if (!ni) return;
        v->items = ni;
        v->cap = ncap;
    }
    v->items[v->count++] = n;
}

static void nodevec_free(struct nodevec *v) { free((void *) v->items); v->items = NULL; v->count = v->cap = 0; }

/* ==================================================================== *
 * Static/reusable style objects -- see htmlatk.h's "reuse, not
 * per-run allocation" note.
 * ==================================================================== */

static struct style *BoldSt, *ItalicSt, *UnderlineSt, *FixedSt, *LinkTemplateSt, *QuoteSt;
static struct style *SupSt, *SubSt;
static int StylesInited = 0;

static void InitStyles(void)
{
    if (StylesInited) return;

    BoldSt = style_New();
    if (BoldSt) {
        style_SetName(BoldSt, "htmlatk-bold");
        style_AddNewFontFace(BoldSt, (long) fontdesc_Bold);
    }
    ItalicSt = style_New();
    if (ItalicSt) {
        style_SetName(ItalicSt, "htmlatk-italic");
        style_AddNewFontFace(ItalicSt, (long) fontdesc_Italic);
    }
    UnderlineSt = style_New();
    if (UnderlineSt) {
        style_SetName(UnderlineSt, "htmlatk-underline");
        style_AddUnderline(UnderlineSt);
    }
    FixedSt = style_New();
    if (FixedSt) {
        style_SetName(FixedSt, "htmlatk-fixed");
        style_AddNewFontFace(FixedSt, (long) fontdesc_Fixed);
        style_SetFontFamily(FixedSt, "andytype");
    }
    LinkTemplateSt = style_New();
    if (LinkTemplateSt) {
        style_SetName(LinkTemplateSt, "htmlatk-link");
        style_AddUnderline(LinkTemplateSt);
        style_AddAttribute(LinkTemplateSt, "color", "blue");
    }
    /* <blockquote>: a quarter inch more left margin than its context
       (style_LeftMargin is relative), so each nested level of a quoted
       reply steps in, as Thunderbird's do.  style_QuoteBar draws a bar
       beside each level, as Thunderbird does (2026-11-30). */
    QuoteSt = style_New();
    if (QuoteSt) {
        style_SetName(QuoteSt, "htmlatk-quote");
        style_SetNewLeftMargin(QuoteSt, style_LeftMargin, (long) 16384, style_Inches);
        style_AddQuoteBar(QuoteSt);	/* a bar per level, drawtxtv.c */
    }
    /* <sup>/<sub>: the standard template's superscript and subscript
       (default.tpl), six points up or two down, two points smaller.
       Amazon sets prices as <sup>$</sup>15<sup>99</sup>. */
    SupSt = style_New();
    if (SupSt) {
        style_SetName(SupSt, "htmlatk-sup");
        style_SetFontScript(SupSt, style_PreviousScriptMovement, -6, style_Points);
        style_SetFontSize(SupSt, style_PreviousFontSize, -2);
    }
    SubSt = style_New();
    if (SubSt) {
        style_SetName(SubSt, "htmlatk-sub");
        style_SetFontScript(SubSt, style_PreviousScriptMovement, 2, style_Points);
        style_SetFontSize(SubSt, style_PreviousFontSize, -2);
    }
    StylesInited = 1;
}

/* Small process-lifetime cache for arbitrary CSS color-ish values
   (style="color:..."/"background-color:...", <font color>) -- see
   htmlatk.h's reuse note. Keyed by "attrname\x01value" so the same
   literal color string used as foreground vs. background never
   collides. Capped; beyond the cap this degrades to one-off
   allocation (never reused, never freed here -- a bounded process-
   lifetime style leak for a pathological input with hundreds of
   distinct colors, same "best effort, not a crash" posture as the
   growable-buffer OOM paths above). */
struct colorcache_entry { char *key; struct style *st; };
#define COLORCACHE_MAX 64
static struct colorcache_entry ColorCache[COLORCACHE_MAX];
static int ColorCacheCount = 0;

/* Normalizes a CSS color value (from style="color:.../background-
   color:..." or <font color>) into something XParseColor -- the real
   name/hex resolver every ATK color ultimately goes through, see
   src/atk/basics/x/xcmap.c:180's xcolormap__SetColor -- can actually
   parse. XParseColor understands standard X11 color names and X11's
   old-style #RGB/#RRGGBB/#RRRGGGBBB/#RRRRGGGGBBBB hex (identical to
   CSS's own hex syntax), but knows nothing of CSS's rgb()/rgba()
   functional syntax or CSS-only keywords like inherit/currentColor/
   transparent -- those were previously passed through verbatim into
   style_AddAttribute and would silently fail deep in XParseColor (a
   stderr print, no color applied), which is what a design review
   caught (real fixture 15 has both `color:rgba(27,27,27,0.65)` and
   `color:inherit`).

   Returns a pointer into outbuf (caller-owned, at least 8 bytes) for
   an rgb()/rgba() value converted to "#RRGGBB". ATK colors have no
   alpha, so a partial alpha is blended onto white, the page default
   (LinkedIn's rgba(0,0,0,0.75) text becomes #404040). Returns NULL
   for inherit/initial/unset/currentColor/transparent, for an alpha
   of 0 (LinkedIn's outlined buttons have background-color
   rgba(0,0,0,0), which drew as solid black before 2026-11-14), or
   an empty value -- there is no cascade here to inherit *from*, so
   "apply no color override" is the correct semantic, not a guess, and
   NULL propagates out through AttrColorStyleFor/marks_push (see
   marks_push's own note on why callers must not just assume every
   push succeeds) to mean exactly that. Anything else (presumably a
   bare color name) passes through unchanged -- CSS's common named
   colors and X11's rgb.txt overlap heavily, and a name that doesn't
   overlap fails exactly the way it already did before this function
   existed, not a new failure mode, just no longer reached for the
   rgb()/rgba()/keyword cases this function does handle. */
static const char *CssColorToX11(const char *value, char *outbuf, size_t outbufsz)
{
    char tmp[64];
    size_t i, n;
    long r, g, b;
    char *p, *endp;

    while (*value == ' ' || *value == '\t') ++value;
    n = strlen(value);
    while (n > 0 && (value[n - 1] == ' ' || value[n - 1] == '\t')) --n;
    if (n == 0) return NULL;
    if (n >= sizeof(tmp)) return value; /* implausibly long -- not ours to fix, pass through */
    for (i = 0; i < n; ++i) tmp[i] = (char) tolower((unsigned char) value[i]);
    tmp[n] = '\0';

    if (strcmp(tmp, "inherit") == 0 || strcmp(tmp, "initial") == 0
        || strcmp(tmp, "unset") == 0 || strcmp(tmp, "currentcolor") == 0
        || strcmp(tmp, "transparent") == 0)
        return NULL;

    if (strncmp(tmp, "rgb(", 4) == 0 || strncmp(tmp, "rgba(", 5) == 0) {
        if (outbufsz < 8) return NULL;
        p = strchr(tmp, '(');
        if (!p) return value; /* malformed -- let XParseColor fail on it as-is, same as before */
        ++p;
        r = strtol(p, &endp, 10);
        if (endp == p || *endp == '%') return NULL; /* percentages/malformed -- don't guess a color */
        p = endp; while (*p == ' ' || *p == ',') ++p;
        g = strtol(p, &endp, 10);
        if (endp == p || *endp == '%') return NULL;
        p = endp; while (*p == ' ' || *p == ',') ++p;
        b = strtol(p, &endp, 10);
        if (endp == p || *endp == '%') return NULL;
        if (r < 0) r = 0; if (r > 255) r = 255;
        if (g < 0) g = 0; if (g > 255) g = 255;
        if (b < 0) b = 0; if (b > 255) b = 255;
        p = endp; while (*p == ' ' || *p == ',' || *p == '/') ++p;
        if (*p != ')' && *p != '\0') {
            double a = strtod(p, &endp);
            if (endp == p) return NULL;
            if (*endp == '%') a /= 100.0;
            if (a <= 0.0) return NULL;
            if (a < 1.0) {
                r = (long) (r * a + 255 * (1.0 - a) + 0.5);
                g = (long) (g * a + 255 * (1.0 - a) + 0.5);
                b = (long) (b * a + 255 * (1.0 - a) + 0.5);
            }
        }
        sprintf(outbuf, "#%02lx%02lx%02lx", r, g, b);
        return outbuf;
    }

    /* CSS custom properties: var(--name) has no value here, since there
       is no cascade to look it up in, so it gives no color unless it
       names a fallback, var(--name, fallback), which is used.  Passed
       through, they reached X as color names and logged "couldn't
       parse color name var(--body-bg)" (Amazon, 2026-11-16). */
    if (strncmp(tmp, "var(", 4) == 0) {
        const char *fb, *res;
        char fbuf[64];
        int depth = 0;
        size_t k;

        for (fb = tmp + 4; *fb; ++fb) {
            if (*fb == '(') ++depth;
            else if (*fb == ')') { if (depth-- == 0) break; }
            else if (*fb == ',' && depth == 0) break;
        }
        if (*fb != ',') return NULL;
        strncpy(fbuf, fb + 1, sizeof(fbuf) - 1);
        fbuf[sizeof(fbuf) - 1] = '\0';
        k = strlen(fbuf);
        if (k > 0 && fbuf[k - 1] == ')') fbuf[--k] = '\0';	/* var()'s own close */
        res = CssColorToX11(fbuf, outbuf, outbufsz);
        if (!res || res == outbuf) return res;
        if (strlen(res) >= outbufsz) return NULL;		/* res points into fbuf: copy it out */
        strcpy(outbuf, res);
        return outbuf;
    }
    /* Any other function (hsl(), color-mix(), ...) isn't a color name
       X knows: no color, rather than a warning per use. */
    if (strchr(tmp, '(')) return NULL;

    return value;
}

static struct style *AttrColorStyleFor(const char *attrname, const char *value)
{
    char key[300];
    char colorbuf[16];
    int i;
    struct style *st;

    if (!value || !*value) return NULL;
    value = CssColorToX11(value, colorbuf, sizeof(colorbuf));
    if (!value) return NULL;
    sprintf(key, "%.32s\1%.256s", attrname, value);
    for (i = 0; i < ColorCacheCount; ++i) {
        if (strcmp(ColorCache[i].key, key) == 0) return ColorCache[i].st;
    }
    st = style_New();
    if (!st) return NULL;
    style_AddAttribute(st, (char *) attrname, (char *) value);
    if (ColorCacheCount < COLORCACHE_MAX) {
        ColorCache[ColorCacheCount].key = dupstr(key);
        ColorCache[ColorCacheCount].st = st;
        if (ColorCache[ColorCacheCount].key) ++ColorCacheCount;
    }
    return st;
}

/* <font size="N">, N clamped to HTML's traditional 1-7 range -- a
   small fixed cache, same reuse reasoning as the bold/italic/
   underline statics above (there are only 7 possible buckets). */
static struct style *FontSizeCache[8]; /* index 1..7 used */

static struct style *FontSizeStyleFor(long n)
{
    static const long points[8] = { 0, 8, 10, 12, 14, 18, 24, 32 };
    if (n < 1) n = 1;
    if (n > 7) n = 7;
    if (!FontSizeCache[n]) {
        struct style *st = style_New();
        if (!st) return NULL;
        style_SetFontSize(st, style_ConstantFontSize, points[n]);
        FontSizeCache[n] = st;
    }
    return FontSizeCache[n];
}

/* CSS font-size:...px/pt, an arbitrary point value (not the fixed
   1-7 legacy scale FontSizeStyleFor above serves) -- same linear-
   scan-cache-with-a-cap shape as ColorCache above, keyed by the
   already-resolved point value rather than a string (ParseCssFontSizePoints
   has already done the real parsing/unit-conversion work by the time
   this is called, so there's no raw string left worth deduplicating
   on). Capped for the same reason ColorCache is: real fixtures only
   ever use a handful of distinct sizes, so the cap is never reached
   in practice, and past it this just degrades to one-off allocation
   rather than failing. */
#define POINTSIZECACHE_MAX 32
static struct { long pt; struct style *st; } PointSizeCache[POINTSIZECACHE_MAX];
static int PointSizeCacheCount = 0;

static struct style *PointSizeStyleFor(long pt)
{
    int i;
    struct style *st;
    for (i = 0; i < PointSizeCacheCount; ++i) {
        if (PointSizeCache[i].pt == pt) return PointSizeCache[i].st;
    }
    st = style_New();
    if (!st) return NULL;
    style_SetFontSize(st, style_ConstantFontSize, pt);
    if (PointSizeCacheCount < POINTSIZECACHE_MAX) {
        PointSizeCache[PointSizeCacheCount].pt = pt;
        PointSizeCache[PointSizeCacheCount].st = st;
        ++PointSizeCacheCount;
    }
    return st;
}

/* CSS font-size: smaller/larger -- relative to whatever size is
   already in effect at this point in the document, unlike every
   other case above (all of which set an absolute size regardless of
   context). ATK's style system already has exactly this notion:
   style_PreviousFontSize adds Operand points to the ambient size
   instead of replacing it (src/atk/text/text.c:1734-1736,
   sv->CurFontSize += styleptr->FontSize.Operand); fnote.c already
   uses it this same way, style_SetFontSize(Style,
   style_PreviousFontSize, -2), to make footnote text 2pt smaller than
   its surrounding body text. Reusing that exact delta for CSS
   "smaller"/"larger" (rather than inventing a different one) keeps
   this consistent with the one other place in the tree that already
   makes this same "a couple points off the ambient size" judgment
   call. Only two styles ever needed, so a bare pair of statics is
   simpler than a cache. */
static struct style *SmallerSt = NULL, *LargerSt = NULL;

static struct style *RelativeFontSizeStyleFor(int larger)
{
    struct style **cache = larger ? &LargerSt : &SmallerSt;
    if (!*cache) {
        struct style *st = style_New();
        if (!st) return NULL;
        style_SetFontSize(st, style_PreviousFontSize, larger ? 2 : -2);
        *cache = st;
    }
    return *cache;
}

/* Turns a CSS font-family list into one comma-separated family name
   for style_SetFontFamily ('EconomistSerif, ui-serif, Georgia, "Times
   New Roman", serif' -> "EconomistSerif,ui-serif,Georgia,TimesNewRoman,
   serif"). xfontd.c passes it to fontconfig, which uses the first
   installed family in the list, as a browser does. Keeping only the
   first name (the old behavior) lost every fallback whenever a
   newsletter named its own web font first, and fontconfig's default
   for an unknown family is a sans face. Quotes and all blanks are
   dropped: fontconfig ignores blanks when comparing family names, and
   the datastream's attr:[] reader (style.c) splits on whitespace, so a
   saved message couldn't read a name with a space back. CSS-wide
   keywords (inherit, initial, unset) name no family and are skipped,
   so they leave the parent's font alone. A name that would overflow
   outbuf is dropped whole. Returns 0 (outbuf untouched) if no family
   name remains. */
static int ParseCssFontFamilyList(const char *raw, char *outbuf, size_t bufsz)
{
    char out[256];
    size_t olen = 0;
    const char *p = raw;

    if (!raw || bufsz == 0) return 0;
    while (*p) {
        char name[128];
        size_t nlen = 0;
        const char *end = strchr(p, ',');
        if (!end) end = p + strlen(p);
        for (; p < end; ++p) {
            if (*p == ' ' || *p == '\t' || *p == '"' || *p == '\'') continue;
            if (nlen < sizeof(name) - 1) name[nlen++] = *p;
        }
        name[nlen] = '\0';
        if (*p == ',') ++p;
        if (nlen == 0 || strcasecmp(name, "inherit") == 0
            || strcasecmp(name, "initial") == 0 || strcasecmp(name, "unset") == 0)
            continue;
        /* Emoji and symbol families are never wanted for text, and
           LinkedIn's list (repeats included) ran past this buffer
           before reaching Helvetica, Arial, sans-serif (2026-11-14). */
        if (value_contains_ci(name, "emoji") || value_contains_ci(name, "symbol"))
            continue;
        {
            const char *q = out;
            int dup = 0;
            out[olen] = '\0';
            while (*q && !dup) {
                const char *e = strchr(q, ',');
                size_t l = e ? (size_t) (e - q) : strlen(q);
                if (l == nlen && strncasecmp(q, name, nlen) == 0) dup = 1;
                q = e ? e + 1 : q + l;
            }
            if (dup) continue;
        }
        if (olen + (olen > 0) + nlen >= sizeof(out) || olen + (olen > 0) + nlen >= bufsz)
            continue;
        if (olen > 0) out[olen++] = ',';
        memcpy(out + olen, name, nlen);
        olen += nlen;
    }
    if (olen == 0) return 0;
    out[olen] = '\0';
    strcpy(outbuf, out);
    return 1;
}

/* Same linear-scan-cache-with-a-cap shape as ColorCache/PointSizeCache
   above, keyed by the already-extracted family name string. */
#define FONTFAMILYCACHE_MAX 32
static struct { char *name; struct style *st; } FontFamilyCache[FONTFAMILYCACHE_MAX];
static int FontFamilyCacheCount = 0;

static struct style *FontFamilyStyleFor(const char *name)
{
    int i;
    struct style *st;
    for (i = 0; i < FontFamilyCacheCount; ++i) {
        if (strcmp(FontFamilyCache[i].name, name) == 0) return FontFamilyCache[i].st;
    }
    st = style_New();
    if (!st) return NULL;
    style_SetFontFamily(st, (char *) name);
    if (FontFamilyCacheCount < FONTFAMILYCACHE_MAX) {
        FontFamilyCache[FontFamilyCacheCount].name = dupstr(name);
        FontFamilyCache[FontFamilyCacheCount].st = st;
        if (FontFamilyCache[FontFamilyCacheCount].name) ++FontFamilyCacheCount;
    }
    return st;
}

/* CSS text-align / the legacy align="..." attribute -- horizontal
   paragraph justification. ATK's style system already has this too:
   style_Justification (style.ch) is a plain enum living right beside
   FontSize on the same struct style, applied through the exact same
   mechanism (text.c:1859-1871, sv->CurJustification =
   styleptr->NewJustification, read at line-layout time in
   drawtxtv.c). "FEATURED TITLES" -- a <td align="center"> around a
   single <a> -- was the confirmed live case (wdc: "Centered text
   isn't"): this renderer had literally never read align/text-align
   anywhere before now (grepped clean; the only prior use of "align"
   in this whole file is TableFloatAlign's align="left"/"right"
   FLOAT-positioning signal, an unrelated concept despite the shared
   attribute name). "start" is treated as left (this renderer has no
   RTL concept to make that distinction meaningful); anything else
   (right-to-left keywords, "inherit", ...) falls through to no style
   at all, same as every other CSS parser in this file when it doesn't
   recognize a value. Only 4 possible buckets, so a small fixed cache
   -- same reasoning as BoldSt/ItalicSt/FontSizeCache above -- rather
   than ColorCache's linear-scan shape. */
static struct style *JustificationCache[6]; /* indexed by enum style_Justification */

static struct style *JustificationStyleFor(enum style_Justification j)
{
    if (!JustificationCache[j]) {
        struct style *st = style_New();
        if (!st) return NULL;
        style_SetJustification(st, j);
        JustificationCache[j] = st;
    }
    return JustificationCache[j];
}

static enum style_Justification ParseJustification(const char *v, int *ok)
{
    *ok = 1;
    if (strcasecmp(v, "center") == 0) return style_Centered;
    if (strcasecmp(v, "left") == 0 || strcasecmp(v, "start") == 0) return style_LeftJustified;
    if (strcasecmp(v, "right") == 0) return style_RightJustified;
    if (strcasecmp(v, "justify") == 0) return style_LeftAndRightJustified;
    *ok = 0;
    return style_PreviousJustification;
}

/* ==================================================================== *
 * Render state, break/whitespace bookkeeping (deferred-space model --
 * see htmlatk.c's design notes in the delegated-session report; no
 * live re-reading of dest's already-inserted characters is needed,
 * every decision is driven off small counters updated as this module
 * inserts).
 * ==================================================================== */

/* Used two ways: on the open-mark stack, only style/start are live
   (len is filled in once the tag closes); on the pending-application
   list (see ApplyPendingStyles), all three fields are live. */
struct hax_mark { struct style *style; long start; long len; };

struct hax_listframe { int ordered; int counter; };

/* One flattened block (hax_state's ambient): its background color
   (bg[0] == '\0' for none) and, for a <div>, its max-width (0 for
   none) and where that narrower column sits (lset_HALIGN_*). */
#define HAX_AMBIENT_MAX 8
/* padleft/padright: a flattened wrapper cell's side padding, which
   no leaf of its own can hold (ApplyAmbient). */
struct hax_ambient { char bg[32]; long maxwidth; int halign; long padleft, padright; int side; };
struct hax_state {
    struct text *dest;
    long pos;
    int anyContent;     /* has anything at all been inserted yet */
    int spacePending;   /* a collapsed source space is waiting to be flushed */
    int trailingNL;     /* 0, 1, or 2 (capped) consecutive real newlines at the tail */
    int predepth;
    struct hax_listframe *list; long listcount, listcap;
    struct hax_mark *marks; long markcount, markcap;
    /* Completed (start,len,style) spans, applied in one final pass
       after the whole tree has been walked and every character/view
       has been inserted -- see this file's header comment ("Deferred
       style application") for why this can't happen inline during
       the walk. */
    struct hax_mark *pending; long pendingcount, pendingcap;
    htmlatk_ImageResolver resolver;
    void *resolverRock;
    int hardfail;
    /* TRUE when this walk is rendering a <td>'s own ambient content
       (BuildLsetCell's general-path recursive htmlatk_RenderAmbient
       call), FALSE for the single top-level htmlatk_Render walk over
       the whole message body. See RenderTableAsLset/TryPairFloatedTables'
       own comments on why this gates the "lsetscrollview" routing
       decision -- only the outermost table embedding should ever get
       its own scrollable wrapper; a nested table's composed minwidth
       already flows up into its ancestor row's own minwidth
       (TextMaxEmbeddedLsetMinwidth), so wrapping it too just nests a
       second, redundant scrollbar inside the first one. */
    int nested;
    /* The flattened blocks this walk is inside, innermost last: 1x1
       wrapper tables and <div>s. This renderer can't paint a block's
       background or narrow its width behind flowing text, so the
       tables built inside one carry both instead (ApplyAmbient). */
    struct hax_ambient ambient[HAX_AMBIENT_MAX];
    int ambientDepth;
    /* The color actually painted behind this walk's text: its cell's
       background (own, cascaded, or inherited from where the cell's
       table sits), or white for the message body. See ColorReadableOn. */
    char paintedBg[32];
    /* How many open elements have a background this renderer can't
       paint (HasUnpaintedBg); inside any of them, text colors are
       checked against paintedBg (PushFormattingMarks). */
    int unpaintedDepth;
    /* An element with a background this renderer can't paint whose
       only content is one <img> (SoleImageChild), set at its PRE: the
       image is decoded onto that background instead (ImageBackdrop). */
    const struct htmlnode *backdrop;
    /* No <!DOCTYPE>: a table resets inherited font size, weight,
       style and alignment (InheritsIntoCell). */
    int quirks;
    /* The table cell this walk renders, NULL for the message body: a
       shrink-to-fit table inside it sits at the cell's alignment
       (RenderTableAsLset). */
    const struct htmlnode *cell;
};

/* Handoff from BuildLsetCell/TryRenderFloatImageBlock to the nested
   htmlatk_RenderAmbient walk they start: the background painted
   behind it. Consumed (cleared) by that walk's setup. */
static char NextRenderPaintedBg[32];
/* Likewise what CSS inherits from around the cell: the styles of the
   marks open where it sits, outermost first, which the nested walk
   reopens as its own outermost marks. Each cell is its own walk, so
   without this a color, size or font set on a <div>, <body> or outer
   cell never reached it (LinkedIn's sans <body> font left every cell
   serif, 2026-11-14). Plus the document mode, for the next table. */
#define NEXTRENDER_MAXSTYLES 64
static struct style *NextRenderStyles[NEXTRENDER_MAXSTYLES];
static int NextRenderStyleCount = 0;
static int NextRenderQuirks = 0;

/* Whether an open mark's style is inherited into a nested walk.
   Links, underlines and backgrounds never are: a link's extent is its
   own, and backgrounds travel as paintedBg and the lset colors. Into
   a table in quirks mode, only color and family cross, as Firefox's
   quirk.css has it (and so Thunderbird): "table { text-align: start;
   ... font-size: initial; font-weight: initial; font-style: initial;
   ... }". Each style here carries one property, so the test is
   per style. */
static int InheritsIntoCell(struct style *s, int quirksTable)
{
    enum style_FontSize basis;
    long operand;
    if (!s) return 0;
    if (style_IsAttribute(s, "href") || style_IsAttribute(s, "background-color")
        || style_IsUnderlineAdded(s))
        return 0;
    if (!quirksTable) return 1;
    style_GetFontSize(s, &basis, &operand);
    if (basis != style_PreviousFontSize || operand != 0) return 0;
    if (style_IsAnyAddedFontFace(s, fontdesc_Bold | fontdesc_Italic)) return 0;
    if (style_GetJustification(s) != style_PreviousJustification) return 0;
    return 1;
}

/* Sets the handoff for a walk started from st: NextRenderPaintedBg is
   the cell's own (cascaded) background if it has one, else whatever is
   painted where its table sits -- the innermost flattened block's
   color the table will take (ApplyAmbient), else st's own; the
   inherited styles are filtered for a table (intoTable) per the
   document mode. */
static void SetNextRenderContext(struct hax_state *st, const char *own, int intoTable)
{
    int i;
    const char *bg = own;
    for (i = st->ambientDepth - 1; !bg && i >= 0; --i)
        if (st->ambient[i].bg[0]) bg = st->ambient[i].bg;
    if (!bg) bg = st->paintedBg;
    strncpy(NextRenderPaintedBg, bg, sizeof(NextRenderPaintedBg) - 1);
    NextRenderPaintedBg[sizeof(NextRenderPaintedBg) - 1] = '\0';
    NextRenderStyleCount = 0;
    for (i = 0; i < (int) st->markcount && NextRenderStyleCount < NEXTRENDER_MAXSTYLES; ++i)
        if (InheritsIntoCell(st->marks[i].style, intoTable && st->quirks))
            NextRenderStyles[NextRenderStyleCount++] = st->marks[i].style;
    NextRenderQuirks = st->quirks;
}

/* While a cell's sole nested table is spliced in its place, cells
   inside it look up their background through their own table, which
   has none when the color is the outer cell's: LinkedIn's header icons
   sit in a table inside a white cell and were rendered (their PNG
   transparency blended) against the gray body color instead
   (2026-11-14). Pushing the outer cell's color as an ambient for the
   inner build gives them that. Returns 1 if pushed; pop after. */
static int PushCellAmbient(struct hax_state *st, int hasBg, const char *bg)
{
    struct hax_ambient *a;
    if (!hasBg || st->ambientDepth >= HAX_AMBIENT_MAX) return 0;
    a = &st->ambient[st->ambientDepth++];
    strncpy(a->bg, bg, sizeof(a->bg) - 1);
    a->bg[sizeof(a->bg) - 1] = '\0';
    a->maxwidth = 0;
    a->halign = lset_HALIGN_NONE;
    a->padleft = a->padright = 0;
    a->side = lset_HALIGN_NONE;
    return 1;
}

/* Returns 1 if a mark was actually pushed, 0 if not (NULL style, or a
   realloc failure) -- callers must use this to decide whether they
   opened a mark, not just assume every call here succeeds. Getting
   this wrong is a real bug, not just a style nit: marks_finalize pops
   exactly as many marks as it's told a tag opened, and a caller that
   overcounts (e.g. always incrementing a local "opened" counter
   regardless of whether marks_push actually pushed anything) causes
   marks_finalize to pop marks belonging to an enclosing/earlier tag
   instead, corrupting that unrelated span. See AttrColorStyleFor's
   own note on why NULL returns became common once CSS color
   normalization was added (`inherit`/`transparent`/etc. are frequent
   in real mail and now correctly produce no style at all, not a
   phantom pushed-then-never-really-pushed mark). */
static int marks_push(struct hax_state *st, struct style *s)
{
    if (!s) return 0;
    if (st->markcount >= st->markcap) {
        long ncap = st->markcap ? st->markcap * 2 : 16;
        struct hax_mark *ni = (struct hax_mark *) realloc(st->marks, ncap * sizeof(struct hax_mark));
        if (!ni) return 0;
        st->marks = ni;
        st->markcap = ncap;
    }
    st->marks[st->markcount].style = s;
    st->marks[st->markcount].start = st->pos;
    ++st->markcount;
    return 1;
}

static void pending_push(struct hax_state *st, struct style *style, long start, long len)
{
    if (st->pendingcount >= st->pendingcap) {
        long ncap = st->pendingcap ? st->pendingcap * 2 : 32;
        struct hax_mark *ni = (struct hax_mark *) realloc(st->pending, ncap * sizeof(struct hax_mark));
        if (!ni) return;
        st->pending = ni;
        st->pendingcap = ncap;
    }
    st->pending[st->pendingcount].style = style;
    st->pending[st->pendingcount].start = start;
    st->pending[st->pendingcount].len = len;
    ++st->pendingcount;
}

/* Pops the top n *open* marks (LIFO) and records each one's now-final
   (start,len,style) into st->pending for real application later --
   does NOT call environment_InsertStyle/WrapStyle here. See this
   file's header comment: text_AlwaysInsertCharacters() auto-extends
   any style span whose range abuts the insertion point (confirmed
   empirically during this task -- inserting characters immediately
   after an already-created span's end silently grows that span to
   swallow the new, unrelated content, and repeats for every further
   insertion after that point). Since this walk keeps inserting more
   document content after any given tag's marks would otherwise be
   finalized, marks cannot be safely materialized until the entire
   walk -- and therefore every insertion -- is complete. */
static void marks_finalize(struct hax_state *st, int n)
{
    int i;
    for (i = 0; i < n; ++i) {
        struct hax_mark m;
        long len;
        if (st->markcount == 0) break;
        m = st->marks[--st->markcount];
        len = st->pos - m.start;
        /* A quote ends at its last line, not on the blank line after
           it: that line's newline stays outside, so the quote bar
           (style_QuoteBar) stops where Thunderbird's does. */
        if (m.style == QuoteSt && st->trailingNL >= 2 && len > 1) --len;
        if (len <= 0) continue;
        pending_push(st, m.style, m.start, len);
    }
}

/* Real, final application of every recorded span -- called exactly
   once, after the main walk loop has finished inserting every
   character and view. Order among independent (or nested) spans does
   not matter here (see htmlatk.h's style-composition note) because
   nothing inserted after this point disturbs anything created here. */
static const struct hax_mark *PendingSortBase;
static long *PendingLeader;

/* By range, then recorded order: groups spans over identical text. */
static int PendingByRange(const void *a, const void *b)
{
    long ia = *(const long *) a, ib = *(const long *) b;
    const struct hax_mark *ma = &PendingSortBase[ia], *mb = &PendingSortBase[ib];
    if (ma->start != mb->start) return (ma->start < mb->start) ? -1 : 1;
    if (ma->len != mb->len) return (ma->len < mb->len) ? -1 : 1;
    return (ia < ib) ? -1 : (ia > ib) ? 1 : 0;
}

/* Recorded order, except that spans over identical text go together,
   at the first one's place, latest-recorded first. */
static int PendingApplyOrder(const void *a, const void *b)
{
    long ia = *(const long *) a, ib = *(const long *) b;
    long la = PendingLeader[ia], lb = PendingLeader[ib];
    if (la != lb) return (la < lb) ? -1 : 1;
    return (ia > ib) ? -1 : (ia < ib) ? 1 : 0;
}

/* Applies the recorded spans innermost first, the order marks_finalize
   records them in (an element's span is recorded when it closes, after
   the elements inside it) -- environment_WrapStyle nests a span around
   the ones already applied inside its range, and applying outer spans
   first lost inner colors (tried 2026-09-28). The exception is two
   spans over exactly the same text: WrapStyle puts the later one
   inside, so there the outer one has to go first. Without that, <a
   href><span style="color:#ffffff">iOS</span></a> came out in the
   link's blue, invisible on The Economist's black footer. */
static void ApplyPendingStyles(struct hax_state *st)
{
    long i, n = st->pendingcount, *order, *leader;
    if (n <= 0) return;
    order = (long *) malloc(n * sizeof(long));
    leader = (long *) malloc(n * sizeof(long));
    if (!order || !leader) { free(order); free(leader); st->hardfail = 1; return; }
    for (i = 0; i < n; ++i) order[i] = i;
    PendingSortBase = st->pending;
    qsort(order, (size_t) n, sizeof(long), PendingByRange);
    for (i = 0; i < n; ++i) {
        const struct hax_mark *m = &st->pending[order[i]];
        const struct hax_mark *prev = (i > 0) ? &st->pending[order[i - 1]] : NULL;
        leader[order[i]] = (prev && prev->start == m->start && prev->len == m->len)
            ? leader[order[i - 1]] : order[i];
    }
    for (i = 0; i < n; ++i) order[i] = i;
    PendingLeader = leader;
    qsort(order, (size_t) n, sizeof(long), PendingApplyOrder);
    for (i = 0; i < n; ++i) {
        const struct hax_mark *m = &st->pending[order[i]];
        struct environment *et = environment_WrapStyle(
            ((struct text *) st->dest)->rootEnvironment,
            m->start, m->len, m->style);
        if (!et) st->hardfail = 1;
    }
    free(order);
    free(leader);
}

static int EndsInWhitespace(struct hax_state *st)
{
    return !st->anyContent || st->trailingNL > 0 || st->spacePending;
}

static void FlushPendingSpace(struct hax_state *st)
{
    if (st->spacePending) {
        text_AlwaysInsertCharacters(st->dest, st->pos, " ", 1);
        ++st->pos;
        st->spacePending = 0;
        st->trailingNL = 0;
        st->anyContent = 1;
    }
}

static void MaybeSpace(struct hax_state *st)
{
    if (!EndsInWhitespace(st)) st->spacePending = 1;
}

/* Inserts a literal (already-formed, no further collapsing) run --
   markers, the href fallback text, hr's dashed rule, etc. Never
   contains an embedded newline in practice; callers that need a
   newline use EnsureLineBreak/EnsureParaBreak instead so the
   trailingNL bookkeeping stays correct. */
static void InsertLiteral(struct hax_state *st, const char *s)
{
    long n = (long) strlen(s);
    if (n == 0) return;
    FlushPendingSpace(st);
    text_AlwaysInsertCharacters(st->dest, st->pos, (char *) s, n);
    st->pos += n;
    st->anyContent = 1;
    st->trailingNL = 0;
    st->spacePending = 0;
}

static void EnsureLineBreak(struct hax_state *st)
{
    st->spacePending = 0;
    if (!st->anyContent) return;
    if (st->trailingNL == 0) {
        text_AlwaysInsertCharacters(st->dest, st->pos, "\n", 1);
        ++st->pos;
        st->trailingNL = 1;
    }
}

static void EnsureParaBreak(struct hax_state *st)
{
    st->spacePending = 0;
    if (!st->anyContent) return;
    while (st->trailingNL < 2) {
        text_AlwaysInsertCharacters(st->dest, st->pos, "\n", 1);
        ++st->pos;
        ++st->trailingNL;
    }
}

/* Same collapsing rules as htmltext.c's emit_text_run/is_collapsible_
   space (0xA0 included -- see that file's own comment on why), just
   driven by the counters above instead of buffer-peeking. */
static int is_collapsible_space(unsigned char c) { return isspace(c) || c == 0xA0; }

static int NodeIsCell(const struct htmlnode *td);
static int NodeIsStyleHidden(const struct htmlnode *n);

/* A soft hyphen (&shy;, U+00AD) marks where a word may break; it is
   drawn only at such a break.  This renderer never breaks words there,
   so it drops them: Latin-1 fonts draw 0xAD as a plain hyphen, and
   Kohl's preheader padding of hundreds of &shy; came out as a column
   of dashes (2026-11-15). */
#define SOFT_HYPHEN 0xAD

static void EmitTextRun(struct hax_state *st, const char *text, long len, int inPre)
{
    long i;

    if (inPre) {
        if (len <= 0) return;
        FlushPendingSpace(st);
        text_AlwaysInsertCharacters(st->dest, st->pos, (char *) text, len);
        st->pos += len;
        st->anyContent = 1;
        st->spacePending = 0;
        st->trailingNL = (text[len - 1] == '\n') ? 1 : 0;
        return;
    }

    i = 0;
    while (i < len) {
        unsigned char c = (unsigned char) text[i];
        if (c == SOFT_HYPHEN) {
            ++i;
        } else if (is_collapsible_space(c)) {
            while (i < len && is_collapsible_space((unsigned char) text[i])) ++i;
            if (!EndsInWhitespace(st)) st->spacePending = 1;
        } else {
            /* batch a run of non-space bytes into one insert call */
            long start = i;
            while (i < len && !is_collapsible_space((unsigned char) text[i])
                   && (unsigned char) text[i] != SOFT_HYPHEN) ++i;
            FlushPendingSpace(st);
            text_AlwaysInsertCharacters(st->dest, st->pos, (char *) text + start, i - start);
            st->pos += (i - start);
            st->anyContent = 1;
            st->trailingNL = 0;
        }
    }
}

/* ==================================================================== *
 * List markers, image placeholder text -- ported 1:1 from htmltext.c's
 * own logic (see htmlatk.h's reuse note); text content, just emitted
 * via InsertLiteral/EmitTextRun instead of appended to a byte buffer.
 * ==================================================================== */

static void listctx_push(struct hax_state *st, int ordered)
{
    if (st->listcount >= st->listcap) {
        long ncap = st->listcap ? st->listcap * 2 : 16;
        struct hax_listframe *ni = (struct hax_listframe *) realloc(st->list, ncap * sizeof(struct hax_listframe));
        if (!ni) return;
        st->list = ni;
        st->listcap = ncap;
    }
    st->list[st->listcount].ordered = ordered;
    st->list[st->listcount].counter = 0;
    ++st->listcount;
}

static void listctx_pop(struct hax_state *st) { if (st->listcount > 0) --st->listcount; }
static struct hax_listframe *listctx_top(struct hax_state *st)
{
    return (st->listcount > 0) ? &st->list[st->listcount - 1] : NULL;
}

static void emit_li_marker(struct hax_state *st)
{
    struct hax_listframe *top = listctx_top(st);
    long depth = st->listcount;
    long indent = (depth > 1) ? (depth - 1) * 2 : 0;
    long i;
    char numbuf[32];

    EnsureLineBreak(st);
    for (i = 0; i < indent; ++i) InsertLiteral(st, " ");
    if (top && top->ordered) {
        ++top->counter;
        sprintf(numbuf, "%d. ", top->counter);
        InsertLiteral(st, numbuf);
    } else {
        InsertLiteral(st, "- ");
    }
}

/* Fills label (a small caller buffer, at least 9 bytes: "img.jpeg" +
   NUL) with "img.<ext>" when a format can be identified, or plain
   "image" otherwise -- the word BuildImgPlaceholder below brackets.
   Prefers mimetypeHint (the real fetched Content-Type, when the
   resolver actually got bytes but something downstream -- e.g. no
   decoder for this format at all, see raster__ReadOtherFormat's
   image/xwd-only gate -- failed to turn them into a displayable
   image: knowing it really was a PNG the toolkit simply can't decode
   is more useful than a placeholder that just says "image") over
   guessing from src's URL path extension (the only signal available
   when the resolver was never called at all -- no resolver installed,
   remote loading off, a non-http(s) scheme). Both are restricted to a
   fixed set of recognized image extensions/subtypes rather than
   echoing whatever trailing token happens to follow the last '.' in
   a URL verbatim -- a tracking-pixel URL's "open.aspx" is not useful
   as "[img.aspx]", and an untrusted sender's src is not a string this
   function should insert into the rendered document unfiltered. */
static void ImgFormatLabel(char label[16], const char *mimetypeHint, const char *src)
{
    static const char *mimeToExt[][2] = {
        {"jpeg", "jpg"}, {"png", "png"}, {"gif", "gif"}, {"webp", "webp"},
        {"bmp", "bmp"}, {"x-icon", "ico"}, {"svg+xml", "svg"},
        {"pbm", "pbm"}, {"pnm", "pnm"}, {"ppm", "ppm"}, {"pgm", "pgm"},
    };
    static const char *knownExt[] = {
        "jpg", "jpeg", "png", "gif", "webp", "bmp", "ico", "svg",
        "pbm", "pnm", "ppm", "pgm",
    };
    size_t i;

    if (mimetypeHint && strncmp(mimetypeHint, "image/", 6) == 0) {
        const char *sub = mimetypeHint + 6;
        for (i = 0; i < sizeof(mimeToExt) / sizeof(mimeToExt[0]); ++i) {
            if (strcmp(sub, mimeToExt[i][0]) == 0) {
                sprintf(label, "img.%s", mimeToExt[i][1]);
                return;
            }
        }
    }

    if (src) {
        const char *p, *dot = NULL, *slash = NULL;
        char ext[8];
        int ei = 0;
        for (p = src; *p && *p != '?' && *p != '#'; ++p) {
            if (*p == '.') dot = p;
            if (*p == '/') slash = p;
        }
        if (dot && (!slash || dot > slash)) {
            ++dot;
            while (dot[ei] && ei < (int) sizeof(ext) - 1 && isalnum((unsigned char) dot[ei])) {
                ext[ei] = (char) tolower((unsigned char) dot[ei]);
                ++ei;
            }
            ext[ei] = '\0';
            for (i = 0; i < sizeof(knownExt) / sizeof(knownExt[0]); ++i) {
                if (strcmp(ext, knownExt[i]) == 0) {
                    sprintf(label, "img.%s", ext);
                    return;
                }
            }
        }
    }

    strcpy(label, "image");
}

/* Builds "[img.png: alt]" / "[img.png]" (or "[image: alt]" / "[image]"
   when no format could be identified, see ImgFormatLabel above) into
   a caller buffer (bufsz must be comfortably larger than any real alt
   text -- truncates rather than overflowing for a pathological alt
   attribute). mimetypeHint is the real fetched Content-Type when
   available (NULL if the resolver was never called or declined -- see
   ImgFormatLabel's own note on why that's the preferred source when
   present). Shared by the top-level inline placeholder and the
   table-cell placeholder. */
static void BuildImgPlaceholder(char *buf, size_t bufsz, const struct htmlnode *n, const char *mimetypeHint)
{
    char label[16];
    const char *alt = htmlpart_GetAttr(n, "alt");

    ImgFormatLabel(label, mimetypeHint, htmlpart_GetAttr(n, "src"));
    if (alt && alt[0]) {
        /* alt text itself gets the same whitespace-collapse treatment
           as ordinary text content per htmltext.h -- reuse htmltext_
           ToText's collapsing indirectly is overkill for a single
           attribute string, so this does a small local collapse. */
        char tmp[512];
        size_t ti = 0, ai = 0, alen = strlen(alt);
        int lastspace = 1;
        while (alt[ai] && ti + 1 < sizeof(tmp)) {
            unsigned char c = (unsigned char) alt[ai++];
            if (isspace(c) || c == 0xA0) {
                if (!lastspace) { tmp[ti++] = ' '; lastspace = 1; }
            } else {
                tmp[ti++] = (char) c;
                lastspace = 0;
            }
        }
        while (ti > 0 && tmp[ti - 1] == ' ') --ti;
        tmp[ti] = '\0';
        (void) alen;
        sprintf(buf, "[%.*s: %.*s]", (int) sizeof(label) - 1, label, (int) (bufsz > 48 ? bufsz - 48 : 1), tmp);
    } else {
        sprintf(buf, "[%.*s]", (int) (bufsz > 4 ? bufsz - 4 : 1), label);
    }
}

static void emit_img_placeholder_inline(struct hax_state *st, const struct htmlnode *n, const char *mimetypeHint)
{
    char buf[600];
    BuildImgPlaceholder(buf, sizeof(buf), n, mimetypeHint);
    MaybeSpace(st);
    InsertLiteral(st, buf);
}

/* ==================================================================== *
 * Image resolution + embedding -- shared by the top-level <img>
 * handler and the table-cell embedder. See htmlatk.h's resolver note.
 * ==================================================================== */

/* Mirrors text822.c's InsertProperObject dispatch table exactly (see
   the Gate-1 research: src/atkams/messages/lib/text822.c around its
   "image/" handling) -- deliberate reuse of established, working
   precedent in this exact codebase, not a fresh design. */
static const char *ImageClassForMimetype(const char *mt)
{
    if (!mt || strncmp(mt, "image/", 6) != 0) return "raster";
    if (strncmp(mt + 6, "gif", 3) == 0 || strncmp(mt + 6, "x-gif", 5) == 0) return "gif";
    if (strncmp(mt + 6, "pbm", 3) == 0 || strncmp(mt + 6, "pnm", 3) == 0
        || strncmp(mt + 6, "ppm", 3) == 0 || strncmp(mt + 6, "pgm", 3) == 0) return "pbm";
    if (strncmp(mt + 6, "jpeg", 4) == 0) return "jpeg";
    if (strncmp(mt + 6, "png", 3) == 0) return "png";
    return "raster";
}

/* Identifies an image's real format from its own leading bytes,
   independent of whatever Content-Type the server claimed. Real-
   world motivating case (media.shelf-awareness.com's book-cover
   images, seen via a live national-grid.html/book-rack repro):
   actual JPEG bytes served under a .gif URL with a genuine, server-
   sent "Content-Type: image/gif" header. That is not this module's
   bug, and not a gif__Load bug either -- confirmed directly by
   fetching the exact URLs, running `file` on the bytes (reports
   "JPEG image data"), and feeding those same bytes to the real ATK
   gif class headlessly, which correctly rejects them at the GIF
   signature check gifin_open_file() does first. The decoder was
   never broken; the label was.

   Only ever consulted from RenderImageInline() AFTER the server-
   labeled decoder attempt already failed -- trusting the declared
   Content-Type first is still correct and free for the overwhelming
   common case where it's accurate; this is a fallback for the real
   world's mislabeled minority, not a replacement for believing
   servers at all. Returns NULL, not a guess, for anything this
   module doesn't recognize -- an unidentified magic number should
   fall through to the ordinary placeholder, not a second wrong
   attempt. Recognizes png here for the same reason it recognizes
   jpeg/gif: ImageClassForMimetype() now routes "image/png" to the
   real png class (src/atk/basics/common/png.c), so a mislabeled-as-
   something-else real PNG works through this same retry path with no
   further change here, which is exactly the point of sniffing the
   bytes instead of the filename. */
static const char *SniffImageMimetype(const unsigned char *bytes, long len)
{
    if (!bytes || len < 4) return NULL;
    if (bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF) return "image/jpeg";
    if (len >= 6 && (memcmp(bytes, "GIF87a", 6) == 0 || memcmp(bytes, "GIF89a", 6) == 0)) return "image/gif";
    if (len >= 8 && memcmp(bytes, "\x89PNG\r\n\x1a\n", 8) == 0) return "image/png";
    return NULL;
}

/* Attempts to read already-fetched, not-yet-CTE-decoded-by-us raw
   bytes (the resolver hands back fully decoded image bytes, so
   encoding is always "" here -- see image__ReadOtherFormat's contract
   in src/atk/basics/common/image.c, which only re-decodes base64/qp
   itself when told to) into targetObj via fmemopen, matching Gate 1's
   validated approach (see the delegated-session smoke test). Returns
   the ReadOtherFormat result; does not destroy targetObj on failure --
   that is the caller's job, since the caller also owns how targetObj
   was created. */
static boolean TryReadImageInto(struct dataobject *targetObj, const char *mimetype,
                                  unsigned char *bytes, long len)
{
    FILE *fp;
    boolean ok;

    if (!targetObj || !bytes || len <= 0) return FALSE;
    fp = fmemopen(bytes, (size_t) len, "r");
    if (!fp) return FALSE;
    ok = dataobject_ReadOtherFormat(targetObj, fp, (char *) mimetype, "", NULL);
    fclose(fp);
    return ok;
}

/* Redirects fd 2 (stderr) to /dev/null for the duration of a single
   speculative decode attempt this function expects to fail routinely
   now that a first attempt failing is a normal, handled step (trigger
   the sniff-based retry) rather than a real problem -- gif__Load's own
   "Couldn't read GIF image." (gif.c) has no way to know it's being
   tried speculatively and will print on every mislabeled-as-gif image,
   which is now the common case for some real-world senders (shelf-
   awareness.com), not the rare one. Deliberately local to just this
   one call via dup2 save/restore, not a change to gif.c itself: gif__Load
   is called from other places in the app (gif__Read, gif__Ident) that
   have nothing to do with html image rendering and should keep
   whatever diagnostic behavior they already have. Restores stderr
   unconditionally even if open()/dup() failed partway (savedFd < 0 is
   checked before the restoring dup2, not assumed to have succeeded). */
static int SuppressStderrBegin(void)
{
    int savedFd;
    int devnull;
    fflush(stderr);
    savedFd = dup(2);
    devnull = open("/dev/null", O_WRONLY);
    if (devnull >= 0) { dup2(devnull, 2); close(devnull); }
    return savedFd;
}

static void SuppressStderrEnd(int savedFd)
{
    fflush(stderr);
    if (savedFd >= 0) { dup2(savedFd, 2); close(savedFd); }
}

/* Best-effort, preference-gated tracking-pixel detector, checked
   BEFORE the resolver is ever called -- not after the bytes come
   back. The fetch itself is the tracking signal (a sender's server
   logs the request whether or not the image is ever actually drawn),
   so deciding to hide a beacon only after downloading it is already
   too late; this has to keep the request from happening at all.
   Two independent signals, either one is enough: an explicit 0x0 or
   1x1 declared size (real content photos/icons essentially never
   declare that), or a giveaway keyword in the URL. Both are common,
   neither is reliable alone -- a beacon that declares real dimensions
   or lives at an unremarkable URL still gets through, and a handful
   of legitimately tiny real icons (e.g. a 1px spacer used for layout,
   not tracking) could get caught. That's an accepted tradeoff, not a
   bug: see the "ams.blockbeaconimages" option text (options.c) for
   the same caveat stated for the user. */
static boolean LooksLikeBeacon(const struct htmlnode *n, const char *src)
{
    static const char *keywords[] = {
        "beacon", "pixel", "/track", "tracking", "open.aspx",
        "openrate", "spacer.gif", "1x1", "/o.gif",
    };
    const char *w = htmlpart_GetAttr(n, "width");
    const char *h = htmlpart_GetAttr(n, "height");
    size_t i;

    if (w && h) {
        long wi = strtol(w, NULL, 10);
        long hi = strtol(h, NULL, 10);
        if ((wi == 0 || wi == 1) && (hi == 0 || hi == 1)) return TRUE;
    }

    if (src) {
        char lower[512];
        size_t li = 0;
        while (src[li] && li + 1 < sizeof(lower)) {
            lower[li] = (char) tolower((unsigned char) src[li]);
            ++li;
        }
        lower[li] = '\0';
        for (i = 0; i < sizeof(keywords) / sizeof(keywords[0]); ++i) {
            if (strstr(lower, keywords[i])) return TRUE;
        }
    }

    return FALSE;
}

/* Scale a successfully-decoded image to its HTML-declared width=/height=
   attributes, if given -- RenderImageInline never applied these at all,
   the decoded image always displayed at its native pixel size. Real
   marketing HTML routinely relies on the browser to do this: several
   icons on the same page sharing one full-size source asset, each
   individually scaled down via width=/height=. Confirmed live
   2026-08-19 against a real National Grid message: three of five
   social-row icons (Facebook/YouTube/Instagram) decode to their native
   100x100px source size while the other two (Twitter 37x38, LinkedIn
   31x31) happen to be pre-sized small files -- both declare
   width="30" -- so the row rendered visibly mismatched, and via
   lpair's max(d0,d1) split-height logic, the whole row's height got
   dragged up to match the oversized icons instead of the intended
   ~30px.

   image_Zoom takes an integer PERCENTAGE (100 = unchanged), not a
   pixel target, and always returns a NEW plain `image` (never a
   `png`/`gif`/`jpeg` subclass instance, see image.c's image__Zoom --
   it constructs via image_New() directly) that the caller owns; the
   original is left untouched and must be destroyed separately if
   replaced. Only called for real `image` subclasses (gif/jpeg/png/pbm)
   -- "raster" is a different class entirely with no image_Width/Zoom
   of its own. */
static void ScaleImageToDeclaredSize(struct dataobject **dobRef, const struct htmlnode *n)
{
    struct image *img = (struct image *) *dobRef;
    const char *wAttr = htmlpart_GetAttr(n, "width");
    const char *hAttr = htmlpart_GetAttr(n, "height");
    /* ParseFixedPixelWidth, not strtol: strtol read width="100%" as
       100 pixels, shrinking every full-width image to 100px (Kohl's,
       2026-11-15).  Percentage widths are htmlimage's (ImagePercent). */
    long declaredW = ParseFixedPixelWidth(wAttr);
    long declaredH = ParseFixedPixelWidth(hAttr);
    long nativeW = image_Width(img);
    long nativeH = image_Height(img);
    long targetW, targetH, xzoom, yzoom;
    struct image *scaled;

    if (declaredW <= 0 && declaredH <= 0) return;
    if (nativeW <= 0 || nativeH <= 0) return;

    if (declaredW > 0 && declaredH > 0) {
        targetW = declaredW;
        targetH = declaredH;
    } else if (declaredW > 0) {
        targetW = declaredW;
        targetH = (declaredW * nativeH) / nativeW;
    } else {
        targetH = declaredH;
        targetW = (declaredH * nativeW) / nativeH;
    }
    if (targetW <= 0 || targetH <= 0) return;
    if (targetW == nativeW && targetH == nativeH) return;

    /* Round, don't truncate -- image_Zoom takes an integer PERCENTAGE,
       so truncating here silently asks for a slightly smaller image
       than declaredW/H call for (e.g. targetW=81 over nativeW=240
       wants 33.75%, truncated to 33% -- an image.c fix already rounds
       buildZoomIndex's own fzoom*width pixel math (2026-08-19), but
       that only helps if the percentage handed to it is already
       right; a percentage truncated low here still under-sizes the
       result before that rounding ever gets a chance to compensate).
       Confirmed live 2026-08-20 against real corpus icons (e.g. a
       37x38-native icon downscaled to a declared 30px width) via a
       throwaway decode-diff harness -- image_Zoom's own output now
       lands exactly on targetW/targetH in every case checked. (A
       separate, unrelated gas-meter-icon clipping report investigated
       the same day turned out to be a textview embedded-border issue,
       not a scaling one -- see CellFixedPixelWidth's ICONCELL_WIDTH_PAD
       comment.) */
    xzoom = (targetW * 100 + nativeW / 2) / nativeW;
    yzoom = (targetH * 100 + nativeH / 2) / nativeH;
    if (xzoom <= 0) xzoom = 1;
    if (yzoom <= 0) yzoom = 1;

    scaled = image_Zoom(img, (unsigned int) xzoom, (unsigned int) yzoom);
    if (scaled && (struct dataobject *) scaled != *dobRef) {
        dataobject_Destroy(*dobRef);
        *dobRef = (struct dataobject *) scaled;
    }
}

/* Resolves and decodes n's <img> src into a ready-to-embed image
   dataobject (scaled to its declared size, border suppressed), or
   returns NULL if it can't be used. Factored out of RenderImageInline
   (which still contains the full account of the resolve/decode/sniff-
   retry logic and remains its only caller for now) in anticipation of
   a future BuildLsetCell path that attaches a sole-image table cell's
   imagev DIRECTLY as its lset leaf's view, instead of going through
   the generic "wrap cell content in a text object" path -- that
   wrapping silently pads a lone icon with the surrounding line's
   text-font ascent (drawtxtv.c's AllocateLineItem reserves ascent
   space above ANY embedded view unconditionally, on the assumption
   it's sitting on a real text baseline; a cell whose only content is
   one image has no real baseline for that assumption to hold, and the
   padding it adds is invisible but real -- live-confirmed 2026-08-20,
   National Grid's social-icon row: the divider bar beside it ended up
   visibly higher than the icons' true vertical center because of
   exactly this, compounded across nesting levels). Not wired up yet:
   these icon cells are also wrapped in <a href> for click-through,
   and that click-through currently rides on the href-as-text-style-
   mark mechanism (see htmlatk_LinkAt), which a direct imagev leaf
   would have no equivalent for -- see the "Book Rack" case (wdc,
   2026-08-20) for the harder version of this same click-through-vs-
   lset question before building on this.

   *outBeaconBlocked and *outPlaceholderHint are always set (blocked
   defaults FALSE, hint defaults NULL) -- RenderImageInline's own
   three-way placeholder-vs-silence decision is unchanged, just now
   driven by these out-params. Caller owns the returned dataobject and
   must free() *outPlaceholderHint when non-NULL. */
static int ColorRGB(const char *c, int *r, int *g, int *b);

/* PNG transparency is blended onto one color at decode time, since
   images have no alpha plane: use the background painted behind
   this image. */
static void SetImageAlphaBg(struct hax_state *st, const char *bg)
{
    int r, g, b;
    long rgb;
    if (!ColorRGB(bg ? bg : st->paintedBg, &r, &g, &b)) r = g = b = 255;
    rgb = ((long) r << 16) | (g << 8) | b;
    png_SetAlphaBackground(rgb);
    gif_SetAlphaBackground(rgb);
}

static int TextIsAllSpace(const struct htmlnode *t);

/* The <img> that is n's only content (whitespace aside), or NULL. */
static const struct htmlnode *SoleImageChild(const struct htmlnode *n)
{
    const struct htmlnode *c, *img = NULL;
    for (c = n->children; c; c = c->next) {
        if (htmlpart_IsText(c) && TextIsAllSpace(c)) continue;
        if (img || !htmlpart_IsElement(c) || strcmp(c->tag, "img") != 0) return NULL;
        img = c;
    }
    return img;
}

/* The element whose background shows behind image n, if it is one
   this renderer can't paint (not a table cell) and n is all it holds:
   the box shrinks to the image, so the background is exactly what the
   image's transparent pixels show, and that element's border-radius
   rounds it.  Amazon's order tracker draws each step as an 18px image
   in a <div> with a background and border-radius 18px: a white
   checkmark on a blue disk, or a transparent pixel on a gray one
   (2026-11-16). */
static int HasUnpaintedBg(const struct htmlnode *n);
static int NodeOwnBgColorX11(const struct htmlnode *td, char *outbuf, size_t outbufsz);
static const struct htmlnode *ImageBackdrop(struct hax_state *st, const struct htmlnode *n, char *bg, size_t bgsz)
{
    const struct htmlnode *b = st->backdrop;
    if (!b || SoleImageChild(b) != n || !NodeOwnBgColorX11(b, bg, bgsz)) return NULL;
    return b;
}

/* CSS border-radius on an image (LinkedIn's round avatars, the
   Economist's editor photo). Images have no alpha plane, so the pixels
   outside the curve are blended into the color painted behind the
   image now, as PNG transparency is (SetImageAlphaBg), antialiased by
   4x4 supersampling like lsetv.c's rounded cells. A palette or bitmap
   image is first made true-color by image_Expand, which converts the
   image in place and returns it: this took that return for failure and
   left every palette image square (Amazon's checkmark PNG,
   2026-11-16). */
static long CssBorderRadius(const struct htmlnode *n);
#define IMGRR_SUB 4
static void RoundImageCorners(struct dataobject **dobRef, const struct htmlnode *n, struct hax_state *st)
{
    struct image *img = (struct image *) *dobRef;
    char bgbuf[32];
    const struct htmlnode *bd = ImageBackdrop(st, n, bgbuf, sizeof(bgbuf));
    long r = CssBorderRadius(n), w, h, i, j, x, y, k, sx, sy, cov;
    long ncov = IMGRR_SUB * IMGRR_SUB;
    int br, bgr, bb;
    double dx, dy;
    unsigned char *p;

    if (r <= 0 && bd) r = CssBorderRadius(bd);
    if (r <= 0) return;
    if (!TRUEP(img)) image_Expand(img);
    if (!TRUEP(img) || image_Pixlen(img) != 3) return;
    w = image_Width(img);
    h = image_Height(img);
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r <= 0) return;
    if (!ColorRGB(st->paintedBg, &br, &bgr, &bb)) br = bgr = bb = 255;
    for (j = 0; j < r; ++j)
        for (i = 0; i < r; ++i) {
            cov = 0;	/* samples inside the curve, centered at (r, r) */
            for (sy = 0; sy < IMGRR_SUB; ++sy)
                for (sx = 0; sx < IMGRR_SUB; ++sx) {
                    dx = r - (i + (sx + 0.5) / IMGRR_SUB);
                    dy = r - (j + (sy + 0.5) / IMGRR_SUB);
                    if (dx * dx + dy * dy <= (double) r * r) ++cov;
                }
            if (cov == ncov) continue;
            for (k = 0; k < 4; ++k) {
                x = (k & 1) ? w - 1 - i : i;
                y = (k & 2) ? h - 1 - j : j;
                /* true-color pixels are R, G, B bytes (imageaux.c's
                   doValToMem), rows unpadded */
                p = image_Data(img) + (y * w + x) * 3;
                p[0] = (unsigned char) ((p[0] * cov + br * (ncov - cov)) / ncov);
                p[1] = (unsigned char) ((p[1] * cov + bgr * (ncov - cov)) / ncov);
                p[2] = (unsigned char) ((p[2] * cov + bb * (ncov - cov)) / ncov);
            }
        }
}

static long CssPixelLength(const char *v);

/* An <img>'s width as a percentage of its container (width="N%" or
   CSS width: N%), or 0; *maxw gets its CSS max-width in pixels, or 0.
   Such an image can't be sized here, since a cell's width isn't known
   until layout: it becomes an htmlimage (htmlimg.ch), which
   htmlimgview scales to fit the width it is given. */
static long ImagePercent(const struct htmlnode *n, long *maxw)
{
    const char *wa = htmlpart_GetAttr(n, "width");
    char *cw = htmlpart_GetStyleProp(n, "width"), *mw;
    long pct = 0;
    char *end;

    if (cw && strchr(cw, '%')) pct = strtol(cw, &end, 10);
    else if (!cw && wa && strchr(wa, '%')) pct = strtol(wa, &end, 10);
    free(cw);
    if (pct <= 0 || pct > 100) return 0;
    *maxw = 0;
    if ((mw = htmlpart_GetStyleProp(n, "max-width")) != NULL) {
        *maxw = CssPixelLength(mw);
        free(mw);
    }
    return pct;
}

static struct dataobject *ResolveImageDataObject(struct hax_state *st, const struct htmlnode *n,
                                                   boolean *outBeaconBlocked, char **outPlaceholderHint)
{
    const char *src = htmlpart_GetAttr(n, "src");
    unsigned char *bytes = NULL;
    long len = 0;
    char *mimetype = NULL;
    boolean resolved = FALSE;
    struct dataobject *dob = NULL;
    boolean ok = FALSE;

    *outBeaconBlocked = FALSE;
    *outPlaceholderHint = NULL;

    if (src && st->resolver) {
        if (environ_GetProfileSwitch("ams.blockbeaconimages", TRUE) && LooksLikeBeacon(n, src)) {
            *outBeaconBlocked = TRUE;
            return NULL;
        }
        resolved = (*st->resolver)(st->resolverRock, src, &bytes, &len, &mimetype);
    }

    if (resolved && bytes) {
        int savedErr;
        const char *dobClass;
        *outPlaceholderHint = mimetype ? strdup(mimetype) : NULL;
        dobClass = ImageClassForMimetype(mimetype);
        dob = (struct dataobject *) class_NewObject((char *) dobClass);
        {
            char bgbuf[32];
            SetImageAlphaBg(st, ImageBackdrop(st, n, bgbuf, sizeof(bgbuf)) ? bgbuf : NULL);
        }
        savedErr = SuppressStderrBegin(); /* speculative: a labeled-decode failure here is expected/routine now, see SuppressStderrBegin's own comment */
        ok = dob && TryReadImageInto(dob, mimetype, bytes, len);
        SuppressStderrEnd(savedErr);

        if (!ok) {
            const char *sniffed = SniffImageMimetype(bytes, len);
            if (sniffed && (!mimetype || strcmp(sniffed, mimetype) != 0)) {
                if (dob) dataobject_Destroy(dob);
                dobClass = ImageClassForMimetype(sniffed);
                dob = (struct dataobject *) class_NewObject((char *) dobClass);
                ok = dob && TryReadImageInto(dob, sniffed, bytes, len);
                free(*outPlaceholderHint);
                *outPlaceholderHint = strdup(sniffed); /* the truth, whether or not this retry itself succeeded */
            }
        }
        png_SetAlphaBackground(0xFFFFFFL);
        gif_SetAlphaBackground(0xFFFFFFL);

        if (ok) {
            /* "raster" (ImageClassForMimetype's fallback for anything
               not gif/jpeg/png/pbm) is a plain dataobject, not an
               `image` subclass -- image_SetNoBorder is only valid on
               the classes that actually have that field. */
            if (strcmp(dobClass, "raster") != 0) {
                long maxw = 0, pct = ImagePercent(n, &maxw);
                struct htmlimage *hi;

                if (!pct) ScaleImageToDeclaredSize(&dob, n);
                RoundImageCorners(&dob, n, st);
                if (pct && (hi = (struct htmlimage *) class_NewObject("htmlimage")) != NULL) {
                    image_Duplicate((struct image *) dob, (struct image *) hi);
                    htmlimage_SetPercent(hi, pct);
                    htmlimage_SetMaxWidth(hi, maxw);
                    dataobject_Destroy(dob);
                    dob = (struct dataobject *) hi;
                }
                image_SetNoBorder((struct image *) dob, TRUE);
            }
            free(bytes);
            free(mimetype);
            return dob;
        }
        if (dob) dataobject_Destroy(dob);
    }
    free(bytes);
    free(mimetype);
    return NULL;
}

/* Top-level (non-table-cell) <img> handling: try a real embed via the
   resolver; on any failure (no resolver, resolver declines, format
   unsupported) fall back to the inline text placeholder. If the
   server-declared Content-Type's decoder fails, retries once against
   whatever SniffImageMimetype() identifies from the bytes themselves
   -- see that function's own note on why (a mislabeled-but-otherwise-
   fine image, e.g. real JPEG bytes served as "image/gif") and why
   this is a fallback attempted only after the declared type already
   failed, not a first-choice replacement for it. */
/* For an image that can't be shown (blocked as a beacon, not
   fetched, undecodable) inside a backdrop element (ImageBackdrop):
   its declared box in the backdrop's color, rounded like it, which is
   what a browser shows behind a transparent image.  Amazon's pending
   tracker steps are a transparent pixel.gif, which LooksLikeBeacon
   blocks, on a gray disk; htmlprv fetches nothing, so its completed
   steps came out as alt text wrapped down an 18px cell (2026-11-16).
   NULL without a backdrop or a declared pixel size. */
static struct dataobject *BackdropBox(struct hax_state *st, const struct htmlnode *n)
{
    char bg[32];
    char *cw, *ch;
    long w, h, i;
    int r, g, b;
    struct image *img;
    struct dataobject *dob;
    unsigned char *p;

    if (!ImageBackdrop(st, n, bg, sizeof(bg)) || !ColorRGB(bg, &r, &g, &b)) return NULL;
    cw = htmlpart_GetStyleProp(n, "width");
    ch = htmlpart_GetStyleProp(n, "height");
    w = ParseFixedPixelWidth(cw ? cw : htmlpart_GetAttr(n, "width"));
    h = ParseFixedPixelWidth(ch ? ch : htmlpart_GetAttr(n, "height"));
    free(cw);
    free(ch);
    if (w <= 0 || h <= 0 || w > 2000 || h > 2000) return NULL;
    img = image_New();
    if (!img) return NULL;
    image_newTrueImage(img, w, h);
    for (i = 0, p = image_Data(img); i < w * h; ++i) {
        *p++ = (unsigned char) r;
        *p++ = (unsigned char) g;
        *p++ = (unsigned char) b;
    }
    dob = (struct dataobject *) img;
    RoundImageCorners(&dob, n, st);
    image_SetNoBorder((struct image *) dob, TRUE);
    return dob;
}

/* Whether an enclosing flattened block narrows or pads the column
   (hax_state's ambient), which only rows get (ApplyAmbient). */
static int AmbientHasColumn(const struct hax_state *st)
{
    int i;
    for (i = 0; i < st->ambientDepth; ++i)
        if (st->ambient[i].maxwidth > 0 || st->ambient[i].padleft > 0 || st->ambient[i].padright > 0)
            return 1;
    return 0;
}

static void InsertRowView(struct hax_state *st, struct lset *row);

/* A display:block image inside a flattened block with a column:
   embedded as a one-cell row, so it sits in the column as the rows
   around it do.  Inserted into the flow it sat at the window's left
   edge, outside the centered column: Amazon's 568px banner and its
   footer logo (2026-11-16).  The styles open around it (its link)
   are carried into the cell, as TryRenderFloatImageBlock does.
   Returns FALSE, inserting nothing, if this doesn't apply. */
static int TryInsertBlockImageRow(struct hax_state *st, const struct htmlnode *n, struct dataobject *dob)
{
    char *d = htmlpart_GetStyleProp(n, "display");
    int block = d && strcasecmp(d, "block") == 0;
    struct text *it;
    struct lset *leaf;
    struct style *leftSt;
    long k;

    free(d);
    if (!block || !AmbientHasColumn(st)) return FALSE;
    it = (struct text *) class_NewObject("text");
    leaf = (struct lset *) class_NewObject("lset");
    if (!it || !leaf) return FALSE;
    leftSt = JustificationStyleFor(style_LeftJustified);
    if (leftSt) text_SetGlobalStyle(it, leftSt);
    text_AlwaysAddView(it, 0, dataobject_ViewName(dob), dob);
    for (k = 0; k < st->markcount; ++k)
        environment_WrapStyle(it->rootEnvironment, 0, 1, st->marks[k].style);
    text_SetReadOnly(it, TRUE);
    leaf->dobj = (struct dataobject *) it;
    strcpy(leaf->dataname, "text");
    strcpy(leaf->viewname, "htmllinkview");
    leaf->valign = lset_VALIGN_TOP;
    EnsureLineBreak(st);
    FlushPendingSpace(st);
    InsertRowView(st, leaf);
    return TRUE;
}

static void RenderImageInline(struct hax_state *st, const struct htmlnode *n)
{
    boolean beaconBlocked;
    char *placeholderHint;
    struct dataobject *dob = ResolveImageDataObject(st, n, &beaconBlocked, &placeholderHint);

    if (!dob && (dob = BackdropBox(st, n)) != NULL) {
        free(placeholderHint);
        placeholderHint = NULL;
    }
    if (dob && TryInsertBlockImageRow(st, n, dob)) {
        free(placeholderHint);
        return;
    }

    if (dob) {
        FlushPendingSpace(st); /* AddView doesn't collapse into text runs like InsertLiteral does */
        text_AlwaysAddView(st->dest, st->pos, dataobject_ViewName(dob), dob);
        ++st->pos;
        st->anyContent = 1;
        st->trailingNL = 0;
        st->spacePending = 0;
        free(placeholderHint);
        return;
    }
    if (beaconBlocked) {
        /* Deliberately silent -- no placeholder text at all, unlike
           the generic undecodable-image case below. A beacon is
           supposed to be invisible on the original page (that's the
           whole design of a 1x1 or off-screen tracking pixel), so
           rendering nothing is actually more faithful to the source
           than any visible marker would be. It also sidesteps a real
           layout bug a visible placeholder caused in practice: this
           renderer maps HTML tables onto lset/lpair, which sizes
           columns from cell content, and a wide text run standing in
           for what the original page sized as 1x1 blew out a column
           width and shifted the rest of a real message (National
           Grid's open-tracking pixel, first element in the document)
           sideways. See the "ams.blockbeaconimages" option text
           (options.c) -- it documents that a blocked image simply
           vanishes rather than describing what it says here, so this
           behavior is the one users are told to expect. */
        return;
    }
    /* placeholderHint (when non-NULL here) is the best-known real
       format for a resolved-but-undecodable image -- the sniffed
       type if a sniff was attempted (truthful regardless of whether
       the retry itself succeeded), else the server's declared
       Content-Type. */
    emit_img_placeholder_inline(st, n, placeholderHint);
    free(placeholderHint);
}

/* ==================================================================== *
 * Table building. Bounded real C recursion across nested <table>
 * levels -- see htmlatk.h's judgment-call note on why this differs
 * from the rest of this project's no-C-recursion discipline.
 * ==================================================================== */

/* Collects, in document order, every <tr> that belongs directly to
   tablenode -- descending through transparent containers (thead/
   tbody, or any other still-present wrapper) but never into a nested
   <table>, whose own rows are that table's business, not this one's.
   Iterative (explicit stack), even though it isn't in the bounded-
   recursion-is-fine category the table-nesting recursion itself is --
   this one costs nothing extra to make non-recursive and searches
   sibling/child structure, not nesting depth, so there's no reason to
   special-case it. */
static void CollectRows(const struct htmlnode *tablenode, struct nodevec *rows)
{
    struct nodevec stack;
    const struct htmlnode *c;
    long i;

    nodevec_init(&stack);
    nodevec_init(rows);
    /* push in reverse so we pop in document order */
    {
        struct nodevec tmp;
        nodevec_init(&tmp);
        for (c = tablenode->children; c; c = c->next) nodevec_push(&tmp, c);
        for (i = tmp.count - 1; i >= 0; --i) nodevec_push(&stack, tmp.items[i]);
        nodevec_free(&tmp);
    }
    while (stack.count > 0) {
        const struct htmlnode *n = stack.items[--stack.count];
        if (!htmlpart_IsElement(n)) continue;
        if (strcmp(n->tag, "tr") == 0) { nodevec_push(rows, n); continue; }
        if (strcmp(n->tag, "table") == 0) continue; /* nested table: not our row */
        if (n->children) {
            struct nodevec tmp;
            nodevec_init(&tmp);
            for (c = n->children; c; c = c->next) nodevec_push(&tmp, c);
            for (i = tmp.count - 1; i >= 0; --i) nodevec_push(&stack, tmp.items[i]);
            nodevec_free(&tmp);
        }
    }
    nodevec_free(&stack);
}

/* A <table> with exactly one real row containing exactly one real
   <td>/<th> is pure structural boilerplate -- the "bulletproof
   layout" wrapper real marketing HTML uses to box its entire body for
   cross-client compatibility. Confirmed live, National Grid,
   2026-08-16 (wdc's own hand-edited render2_test.ez experiment): the
   WHOLE visible email was wrapped this way, collapsing everything
   into ONE lset leaf at the very top of the document -- a single
   ~2000+ pixel-tall embedded view sitting behind just one of the top
   document's ~68 character positions. That single-character/huge-
   pixel-height disproportion breaks several things downstream that
   assume character count is roughly proportional to vertical space
   (confirmed by reading the source, not just observed): the scrollbar
   elevator's own size (textv.c's getinfo(), total->end = text length
   << FINESCROLL -- no pixel term at all) and reachability via
   MoveForward/^V at narrower window widths (narrower width means more
   text-wrapping inside that one view, making the single already-huge
   line even taller). This renderer has no border/background support
   for tables anyway (see Gate 2's judgment-call log), so a 1x1
   wrapper carries no visual intent worth preserving. Fix: treat it as
   fully transparent -- push its cell's children onto the SAME
   iterative walk stack used for everything else, so whatever's really
   inside (routinely itself a real multi-row table) inserts its own
   rows directly into the CURRENT text's own line flow instead of
   collapsing into one more monolithic wrapper. Applied uniformly
   wherever a <table> tag is encountered by the main walk below (top
   level or nested inside a cell, both go through the same dispatch),
   so chains of nested 1x1 wrappers collapse all the way down, not
   just one level. This is a different, complementary check from
   BuildLsetCell's own NodeIsSoleNestedTable below (which asks "does
   THIS CELL's sole content, once built, resolve to exactly one row" from
   the cell's perspective, coalescing-aware) -- this one asks "is the
   TABLE ELEMENT itself a 1x1 no-op" from the table's own perspective,
   regardless of what's inside or how many rows survive coalescing. */
static int TableIsTrivialWrapper(const struct htmlnode *tablenode, const struct htmlnode **outCellChildren,
                                  const struct htmlnode **outCellNode)
{
    struct nodevec rows;
    const struct htmlnode *tr;
    const struct htmlnode *td;
    const struct htmlnode *foundCell = NULL;
    int result = 0;

    CollectRows(tablenode, &rows);
    if (rows.count == 1) {
        tr = rows.items[0];
        for (td = tr->children; td; td = td->next) {
            if (!htmlpart_IsElement(td)) continue;
            if (!NodeIsCell(td)) continue;
            if (foundCell) { foundCell = NULL; break; } /* more than one real cell */
            foundCell = td;
        }
        if (foundCell) {
            *outCellChildren = foundCell->children;
            *outCellNode = foundCell;
            result = 1;
        }
    }
    nodevec_free(&rows);
    return result;
}

/* A cell with no children at all, or whose only children are
   whitespace-only text nodes, is genuinely empty -- the only case
   worth a fast path (see this file's BuildLsetCell, below, and
   htmlatk.h's judgment-call note on why every other cell, however
   simple, goes through the general recursive path instead of a
   scalar/dispatch shortcut). Uses the same is_collapsible_space test
   EmitTextRun uses for ordinary body text, so "a cell containing only
   a run of spaces/tabs/newlines (or a literal &nbsp;)" is treated the
   same way here as it would be anywhere else in this renderer. */
/* Recurses through wrapper elements (<div>, <span>, and the like) to
   decide whether a node contributes any real visible content -- NOT
   just a shallow direct-children check, which would wrongly call a
   cell "non-empty" just because it contains an empty <div> (real mail
   uses exactly this shape for "hidden preheader" anti-clipping
   padding, e.g. <div style="color:#ffffff">&zwnj; &zwnj; ...</div> --
   confirmed live, National Grid, 2026-08-16: after the &zwnj; fix
   above, that div's own text is nothing but collapsible whitespace,
   but a direct-children-only check never looks inside the div to see
   that). <img> is always "real content" regardless of what's inside
   it -- an unresolvable image still gets a placeholder, so there's
   nothing to look inside. <table> used to get the same unconditional
   treatment ("an empty-looking table can still have visible
   borders"), but that reasoning doesn't hold for THIS renderer: it
   has no border/background rendering at all (see html-mail-rendering-
   design.md's "Known imperfections" note), so a table whose every
   real cell is itself visually empty genuinely has nothing to show --
   treating it as unconditionally non-empty only meant a `<tr>` whose
   sole content is a spacer `<table>` (an extremely common real-world
   shape: `<td><table><tr><td>&nbsp;</td></tr></table></td>`) could
   never be recognized as blank for RowIsEntirelyBlank's own
   consecutive-blank-row coalescing below, unlike a plain
   `<td>&nbsp;</td>` with no nested table, which always could. This
   went unnoticed for a while because it was rarely consequential when
   whole wrapper tables collapsed into one opaque embedded view anyway
   (see the Peeling section in html-mail-rendering-design.md) --
   peeling those wrappers away turns each spacer-table-wrapped row into
   its own independent top-level line, making this gap directly
   visible as extra whitespace. Mutually recursive with CellIsEmpty
   below (forward-declared here) -- plain C recursion, not an explicit
   heap stack: this only ever descends through incidental wrapper
   markup and genuinely trivial nested tables, the same "bounded by
   markup, not document size" reasoning already used for table-nesting
   recursion elsewhere in this file (see htmlatk.h's own note on why
   that's safe). */
static int CellIsEmpty(const struct htmlnode *cellnode);
static int NodeOwnBgColorX11(const struct htmlnode *td, char *outbuf, size_t outbufsz);
static int NodeMinHeight(const struct htmlnode *n);

/* Whether a row with no content is still a visible band: it has a
   pixel height and a background color of its own (the row's or a
   cell's).  Such a row is kept as a filler of that height and color
   (see the blank-row loop in BuildLsetGrid), so the table it sits in
   isn't empty.  Amazon draws its order tracker's connecting lines as
   little tables of 7, 4 and 7px rows, the 4px row colored
   (2026-11-16); counted as empty, the cell holding each was never
   rendered. */
static int RowIsColoredBand(const struct htmlnode *tr)
{
    const struct htmlnode *td;
    char buf[32];
    int h = NodeMinHeight(tr), colored = NodeOwnBgColorX11(tr, buf, sizeof(buf));

    for (td = tr->children; td; td = td->next) {
        int ch;
        if (!htmlpart_IsElement(td) || !NodeIsCell(td)) continue;
        if ((ch = NodeMinHeight(td)) > h) h = ch;
        if (NodeOwnBgColorX11(td, buf, sizeof(buf))) colored = 1;
    }
    return h > 0 && colored;
}

static long CssBorderSide(const struct htmlnode *n, const char *prop, char *color, size_t sz);

/* Whether a <p> or <div> draws a top or bottom border, which is
   something to see even with no content: a divider (see the walk and
   RowRuleBorder). */
static int BlockHasRuleBorder(const struct htmlnode *n)
{
    char c[32];
    if (!htmlpart_IsElement(n) || (strcmp(n->tag, "p") != 0 && strcmp(n->tag, "div") != 0)) return 0;
    return CssBorderSide(n, "border-top", c, sizeof(c)) > 0
        || CssBorderSide(n, "border-bottom", c, sizeof(c)) > 0;
}

/* A blank row's divider: the thickness of the top (else bottom)
   border of a bordered <p>/<div> that is a cell's content, color in
   *color; 0 if none.  Amazon's between its tracker and the shipment
   details is a cell holding only <p style="border-top:solid 1px
   #BBBFBF">, and the blank row was dropped (2026-11-16). */
static long RowRuleBorder(const struct htmlnode *tr, char *color, size_t sz)
{
    const struct htmlnode *td, *c;
    long px;
    for (td = tr->children; td; td = td->next) {
        if (!htmlpart_IsElement(td) || !NodeIsCell(td)) continue;
        for (c = td->children; c; c = c->next) {
            if (!BlockHasRuleBorder(c)) continue;
            if ((px = CssBorderSide(c, "border-top", color, sz)) > 0) return px;
            if ((px = CssBorderSide(c, "border-bottom", color, sz)) > 0) return px;
        }
    }
    return 0;
}

static int NodeIsVisuallyEmpty(const struct htmlnode *n)
{
    const struct htmlnode *c;
    if (htmlpart_IsText(n)) {
        long i;
        for (i = 0; i < n->textlen; ++i) {
            if (!is_collapsible_space((unsigned char) n->text[i])) return 0;
        }
        return 1;
    }
    if (strcmp(n->tag, "img") == 0) return 0;
    if (strcmp(n->tag, "table") == 0) {
        struct nodevec rows;
        long r;
        int empty = 1;
        CollectRows(n, &rows);
        for (r = 0; r < rows.count && empty; ++r) {
            const struct htmlnode *tr = rows.items[r];
            const struct htmlnode *td;
            if (RowIsColoredBand(tr)) { empty = 0; break; }
            for (td = tr->children; td; td = td->next) {
                if (!htmlpart_IsElement(td)) continue;
                if (!NodeIsCell(td)) continue;
                if (!CellIsEmpty(td)) { empty = 0; break; }
            }
        }
        nodevec_free(&rows);
        return empty;
    }
    for (c = n->children; c; c = c->next) {
        if (!NodeIsVisuallyEmpty(c)) return 0;
    }
    return 1;
}

static int CellIsEmpty(const struct htmlnode *cellnode)
{
    const struct htmlnode *c;
    for (c = cellnode->children; c; c = c->next) {
        if (!NodeIsVisuallyEmpty(c)) return 0;
    }
    return 1;
}

/* ==================================================================== *
 * lset-based table construction (BuildLsetGrid/RenderTableAsLset). This
 * is now the ONLY table representation this module produces -- the
 * earlier table/spread path (and the hybrid routing rule that sent
 * colspan/rowspan tables there) is gone as of 2026-08-16. See
 * htmlatk.h's judgment-call log for the full design discussion: each
 * lset row builds its own independent binary-split tree (unlike
 * table/spread's single shared grid), so a colspan cell doesn't need
 * "merging" or a shared grid at all -- it just needs to be a wider-
 * WEIGHTED leaf in its own row's split chain (LsetChainPctWeighted,
 * BuildLsetChain below), with every row's weights expressed as
 * fractions of the same table-wide column count (ComputeTableGrid) so
 * cells in different rows still align visually, the way a real
 * `Date | Description(colspan=3) | Status` header would need to.
 * Reuses CollectRows/CellIsEmpty/htmlatk_Render, the same shared
 * pieces the old table/spread path used, rather than a second
 * parallel tree-walk. Rowspan is NOT given any special vertical
 * handling -- lset rows are independent lines in the surrounding
 * text's own flow with no shared vertical coordinate system, so a
 * cell "reaching down" into a later row has no natural
 * representation here; a rowspan cell's content renders fully within
 * its own starting row instead. Later rows it spans still reserve its
 * column(s) with an empty placeholder (see ComputeTableGrid), so
 * their own cells land in the right columns. *
 * ==================================================================== */

/* Small growable vector of struct lset* -- same shape as this file's
   struct nodevec above (htmlnode*), duplicated rather than templated
   because this codebase has no generic container mechanism and every
   other growable buffer in this file (nodevec, hax_mark stacks) is its
   own small dedicated type; adding a void*-casting generic here would
   be less readable, not more, for a two-call-site helper. */
struct lsetvec { struct lset **items; long count, cap; };

static void lsetvec_init(struct lsetvec *v) { v->items = NULL; v->count = 0; v->cap = 0; }

static void lsetvec_push(struct lsetvec *v, struct lset *n)
{
    if (v->count >= v->cap) {
        long ncap = v->cap ? v->cap * 2 : 8;
        struct lset **ni = (struct lset **) realloc(v->items, ncap * sizeof(*ni));
        if (!ni) return;
        v->items = ni;
        v->cap = ncap;
    }
    v->items[v->count++] = n;
}

static void lsetvec_free(struct lsetvec *v) { free(v->items); v->items = NULL; v->count = v->cap = 0; }

static int BuildLsetGrid(const struct htmlnode *tablenode, struct hax_state *st, struct lsetvec *outRows);
static int NodeIsSoleNestedTable(const struct htmlnode *td, const struct htmlnode **outTable);
static long FloatTableSoleImageWidth(const struct htmlnode *n);
static long LsetFixedContentWidth(struct lset *ls);
static boolean htmlatk_RenderAmbient(struct text *dest, long pos, const struct htmlnode *root,
    const struct htmlnode *ambientTable, const struct htmlnode *ambientRow,
    const struct htmlnode *ambientCell,
    htmlatk_ImageResolver resolver, void *resolverRock, long *lengthOut, int nested);

/* Small paired vector of (leaf, weight) for one row's cells --
   analogous to lsetvec above but carrying each cell's WEIGHT alongside
   it (a plain cell's weight is 1; a colspan="N" cell's weight is N),
   since BuildLsetChain below needs both to compute proportional
   splits. Kept separate from lsetvec (used for rows, which never need
   a weight) rather than adding an unused field there for the row
   case. fixedpx (0 if unset -- see CellFixedPixelWidth) is a THIRD,
   independent per-cell attribute: when set, BuildLsetChain gives this
   leaf an absolute pixel width via lset's new Fixed split types
   instead of a proportional share, and weight is simply ignored for
   that leaf (still set to its normal colspan-derived value regardless,
   for uniformity -- callers other than BuildLsetChain, if any were
   ever added, shouldn't have to know about this special case). px
   (0 if unknown) is the cell's declared pixel width (CellDeclaredPixelWidth):
   when every proportional cell of a chain has one, BuildLsetChain
   divides by those instead of by colspan. */
struct wleaf { struct lset *leaf; long weight; long fixedpx; long px; };
struct wlvec { struct wleaf *items; long count, cap; };

static void wlvec_init(struct wlvec *v) { v->items = NULL; v->count = 0; v->cap = 0; }

static void wlvec_push(struct wlvec *v, struct lset *leaf, long weight, long fixedpx)
{
    if (v->count >= v->cap) {
        long ncap = v->cap ? v->cap * 2 : 8;
        struct wleaf *ni = (struct wleaf *) realloc(v->items, ncap * sizeof(*ni));
        if (!ni) return;
        v->items = ni;
        v->cap = ncap;
    }
    v->items[v->count].leaf = leaf;
    v->items[v->count].weight = weight;
    v->items[v->count].fixedpx = fixedpx;
    v->items[v->count].px = 0;
    ++v->count;
}

static void wlvec_free(struct wlvec *v) { free(v->items); v->items = NULL; v->count = v->cap = 0; }

/* A table's column layout, computed once up front from every source
   row (including ones BuildLsetGrid later drops or splices), so a
   rowspan cell keeps its column(s) reserved in the rows below it.

   ncols is the table-wide column count a cell's weight is expressed
   against, so cells in DIFFERENT rows still line up even though each
   row builds its own independent lset split tree -- e.g. a `Date |
   Description(colspan=3) | Status` header over a 5-cell data row. It
   now includes columns reserved by rowspan: bookrack.html's review
   cards put a 15px `rowspan="5"` spacer beside the review text, and
   without the reservation the text row looked one cell short and was
   padded with a proportional filler that took half its width.

   occ[r*stride+c] is the <td> (and its <tr>) that reserves column c
   of row r from an earlier row, else NULL. collapsible[c] is set when
   every single-column cell in column c is empty and declares no width:
   a browser gives such a column no width at all, where an equal share
   here pushed real content aside (bookrack.html's starred card: an
   empty <td></td> beside the cover took half the cover's cell). On
   allocation failure occ is NULL and callers fall back to plain
   per-row padding. */
struct gridslot { const struct htmlnode *td, *tr; };
struct tablegrid {
    long nrows, stride, ncols;
    struct gridslot *occ;
    char *collapsible;
    /* overlap[r]: a cell in row r spans into a column that a rowspan
       cell from row r-1 already occupies (see RowFirstPlacement). */
    char *overlap;
    int anyoverlap;	/* some cell spans into an already-occupied column */
    /* Side columns (FindSideColumns): row-0 cells at the table's left
       or right edge whose rowspan covers every row. The first nleft
       entries of side[] are the left ones, the rest the right ones.
       The row loop skips them and their columns. */
    const struct htmlnode *side[8];
    int nleft, nside;
    long sidecols;
    /* colfixed[c]: the widest fixed pixel width (CellFixedPixelWidth)
       of any single-column cell in column c, 0 for none. See
       ComputeColumnFixed. NULL if not computed. */
    long *colfixed;
};

/* A <td>/<th> that is drawn.  A display:none cell is no cell at all,
   as in a browser: every table pass asks here, so all of them skip it
   alike.  Kohl's hides its preview text in one (2026-11-15). */
static int NodeIsCell(const struct htmlnode *td)
{
    return htmlpart_IsElement(td) && (strcmp(td->tag, "td") == 0 || strcmp(td->tag, "th") == 0)
        && !NodeIsStyleHidden(td);
}

static long CellColspan(const struct htmlnode *td)
{
    return ParsePositiveInt(htmlpart_GetAttr(td, "colspan"), 1, 1000);
}

static void ComputeTableGrid(const struct nodevec *rows, struct tablegrid *g)
{
    const struct htmlnode *td;
    char *colstate;	/* 0 no single-column cell seen, 1 only empty width-less ones, 2 otherwise */
    long r, c, rowsum, spansum = 0, maxrow = 0;

    g->nrows = rows->count;
    g->ncols = 0;
    g->occ = NULL;
    g->collapsible = NULL;
    g->overlap = NULL;
    g->anyoverlap = 0;
    g->nleft = g->nside = 0;
    g->sidecols = 0;
    for (r = 0; r < rows->count; ++r) {
        rowsum = 0;
        for (td = rows->items[r]->children; td; td = td->next) {
            if (!NodeIsCell(td)) continue;
            rowsum += CellColspan(td);
            if (ParsePositiveInt(htmlpart_GetAttr(td, "rowspan"), 1, 1000) > 1) spansum += CellColspan(td);
        }
        if (rowsum > maxrow) maxrow = rowsum;
    }
    /* A row's cells can be pushed right by at most every rowspan
       cell's own width, so this bounds any column index reached. */
    g->stride = maxrow + spansum;
    if (g->nrows == 0 || g->stride == 0) return;
    g->occ = (struct gridslot *) calloc(g->nrows * g->stride, sizeof(struct gridslot));
    colstate = (char *) calloc(g->stride, 1);
    g->overlap = (char *) calloc(g->nrows, 1);
    if (!g->occ || !colstate || !g->overlap) {
        free(g->occ); free(colstate); free(g->overlap);
        g->occ = NULL;
        g->overlap = NULL;
        g->ncols = maxrow;
        return;
    }
    for (r = 0; r < rows->count; ++r) {
        const struct htmlnode *tr = rows->items[r];
        c = 0;
        for (td = tr->children; td; td = td->next) {
            long cs, rs, rr, k;
            if (!NodeIsCell(td)) continue;
            while (c < g->stride && g->occ[r * g->stride + c].td) ++c;
            cs = CellColspan(td);
            if (c + cs > g->stride) cs = g->stride - c;
            if (cs <= 0) break;
            rs = ParsePositiveInt(htmlpart_GetAttr(td, "rowspan"), 1, 1000);
            for (k = c + 1; k < c + cs; ++k) {
                if (g->occ[r * g->stride + k].td) g->anyoverlap = 1;
                if (r > 0 && g->occ[r * g->stride + k].tr == rows->items[r - 1])
                    g->overlap[r] = 1;
            }
            for (rr = r + 1; rr < r + rs && rr < g->nrows; ++rr) {
                for (k = c; k < c + cs; ++k) {
                    if (!g->occ[rr * g->stride + k].td) {
                        g->occ[rr * g->stride + k].td = td;
                        g->occ[rr * g->stride + k].tr = tr;
                    }
                }
            }
            if (cs == 1) {
                if (CellIsEmpty(td) && !htmlpart_GetAttr(td, "width")) {
                    if (colstate[c] == 0) colstate[c] = 1;
                } else {
                    colstate[c] = 2;
                }
            }
            c += cs;
            if (c > g->ncols) g->ncols = c;
        }
    }
    for (c = 0; c < g->stride; ++c) colstate[c] = (colstate[c] == 1);
    g->collapsible = colstate;
}

static long CellFixedPixelWidth(const struct htmlnode *td, const struct htmlnode *tablenode);

/* A browser sizes a column once, for every row: an empty cell in a
   column whose other rows hold a fixed-width cell is that wide too.
   The Economist's quote block has an icon column of width="32" with
   width="0" spacers above and below it; sized row by row, those rows
   split 50/50 and their text sat far right of the quote's (2026-09-28).
   Fills g->colfixed (see struct tablegrid). */
static void ComputeColumnFixed(struct tablegrid *g, const struct nodevec *rows, const struct htmlnode *tablenode)
{
    long r, c;
    const struct htmlnode *td;
    g->colfixed = NULL;
    if (!g->occ || g->ncols <= 0) return;
    g->colfixed = (long *) calloc(g->stride, sizeof(long));
    if (!g->colfixed) return;
    /* Columns are placed as in ComputeTableGrid: occ holds only the
       slots rowspan cells reach into from earlier rows. */
    for (r = 0; r < rows->count; ++r) {
        c = 0;
        for (td = rows->items[r]->children; td; td = td->next) {
            long cs;
            if (!NodeIsCell(td)) continue;
            while (c < g->stride && g->occ[r * g->stride + c].td) ++c;
            if (c >= g->stride) break;
            cs = CellColspan(td);
            if (cs == 1) {
                long w = CellFixedPixelWidth(td, tablenode);
                if (w > g->colfixed[c]) g->colfixed[c] = w;
            }
            c += cs;
        }
    }
}

static void FreeTableGrid(struct tablegrid *g)
{
    free(g->colfixed); g->colfixed = NULL;
    free(g->occ); g->occ = NULL;
    free(g->collapsible); g->collapsible = NULL;
    free(g->overlap); g->overlap = NULL;
}

/* A row whose only real content is a rowspan cell: every other cell is
   empty. A browser gives such a row almost no height of its own. */
static int RowIsSpanOnly(const struct htmlnode *tr)
{
    const struct htmlnode *td;
    int spans = 0;
    for (td = tr->children; td; td = td->next) {
        if (!NodeIsCell(td)) continue;
        if (ParsePositiveInt(htmlpart_GetAttr(td, "rowspan"), 1, 1000) > 1) ++spans;
        else if (!CellIsEmpty(td)) return 0;
    }
    return spans > 0;
}

/* Should row r be placed before row r-1? True when row r's cells
   overlap the rowspan cell of a span-only row r-1: a browser draws
   them over the top of that cell (overlapping cells are legal HTML
   table layout). bookrack.html's starred review cards do this to put
   a star badge on the cover's corner: <tr><td /><td rowspan="2">cover
   </td></tr><tr><td colspan="2">star</td></tr>. lset can't overlap,
   so the closest placement is above the cover rather than below it,
   where plain row order would put it. */
static int RowFirstPlacement(const struct tablegrid *g, const struct nodevec *rows, long r)
{
    return g->overlap && r > 0 && g->overlap[r] && RowIsSpanOnly(rows->items[r - 1]);
}

static int GridIsSide(const struct tablegrid *g, const struct htmlnode *td)
{
    int i;
    for (i = 0; i < g->nside; ++i) if (g->side[i] == td) return 1;
    return 0;
}

/* Finds side columns: cells at the start or end of row 0 whose rowspan
   covers every row of the table, e.g. bookrack.html's Featured Titles
   heading, <tr><td rowspan="3">star</td><td rowspan="3" width="20" />
   <td>title</td></tr> followed by a spacer row and an author row. Rows
   are built as separate side-by-side strips, so a rowspan cell's whole
   height otherwise lands in its first row, pushing the author far
   below the title. A side column is instead built beside a stack of
   the other rows (BuildLsetGrid). Tables with overlapping cells are
   left alone (RowFirstPlacement handles those). */
static void FindSideColumns(struct tablegrid *g, const struct nodevec *rows)
{
    const struct htmlnode *cellv[64];
    const struct htmlnode *td;
    long n = 0, i, j, rowsum = 0;
    if (!g->occ || g->anyoverlap || rows->count < 2) return;
    for (td = rows->items[0]->children; td && n < 64; td = td->next) {
        if (!NodeIsCell(td)) continue;
        cellv[n++] = td;
        rowsum += CellColspan(td);
    }
    for (i = 0; i < n && g->nside < 8; ++i) {
        if (ParsePositiveInt(htmlpart_GetAttr(cellv[i], "rowspan"), 1, 1000) < rows->count) break;
        g->side[g->nside++] = cellv[i];
        g->sidecols += CellColspan(cellv[i]);
    }
    g->nleft = g->nside;
    if (i == n) {	/* every row-0 cell spans the table: nothing beside it */
        g->nleft = g->nside = 0; g->sidecols = 0;
        return;
    }
    if (rowsum != g->ncols) return;	/* row 0 doesn't reach the right edge */
    for (j = n - 1; j > i && g->nside < 8; --j) {
        if (ParsePositiveInt(htmlpart_GetAttr(cellv[j], "rowspan"), 1, 1000) < rows->count) break;
        g->sidecols += CellColspan(cellv[j]);
    }
    /* right side cells go in left-to-right order */
    for (++j; j < n && g->nside < 8; ++j) g->side[g->nside++] = cellv[j];
}

/* The percentage assigned to one binary lset split's RIGHT child,
   given that this split's own total weight (summed over every leaf
   still inside it, left and right together) is `remainingWeight`, and
   the leaf being peeled off as this split's LEFT child has weight
   `thisWeight` (a plain cell's weight is 1; a colspan="N" cell's
   weight is N -- see ComputeTableGrid above for why weights, not
   counts, are what alignment across rows actually needs).

   Traced (not assumed) from real ATK source: lsetv.c's initkids()
   calls lsetview_HSplit/VSplit(self, v1, v2, ls->pct, TRUE) with
   v1==view-of-ls->left, v2==view-of-ls->right (lsetv.c ~line 143-150).
   HSplit/VSplit (lpair.c:543-570) both funnel into
   lpair__SetUp(..., pct, lpair_PERCENTAGE, ...), whose PERCENTAGE
   branch (lpair.c:498-510) sets objsize[1] = pct (the SECOND arg's
   slot, i.e. l2 == ls->right) and leaves objsize[0] (l1 == ls->left)
   to be whatever ComputeSizesFromTotal derives as "the rest"
   (lpair.c:373-398: objcvt[1] = objsize[1]*totalsize/100; objcvt[1-i]
   = totalsize - objcvt[i], i.e. the complement). So: ls->pct is the
   percentage of *this split's own* available space given to
   ls->right, and ls->left gets the complement (100-pct)% -- not a
   50/50-agnostic value the way the Gate 1 probe's symmetric 2-leaf
   case left ambiguous.

   Given that, pct = 100 * (remainingWeight - thisWeight) / remainingWeight
   -- the fraction of this split's own weight NOT accounted for by the
   leaf being peeled off, i.e. what's left for the right subtree. This
   is a direct generalization of the original equal-weight formula
   (100*(remaining-1)/remaining): when every leaf has weight 1,
   remainingWeight equals the plain leaf-count and thisWeight is
   always 1, reducing to exactly that formula (checked against the old
   N=3/4/5 worked arithmetic in htmlatk.h's judgment-call log -- this
   produces identical results for the equal-weight case, byte for
   byte). Verified by hand for the Date/Description/Status example
   above: weights [1,3,1] over remainingWeight=5 resolve to Date=20%,
   Description=60% (3/5), Status=20% of the row -- and a sibling row
   with weights [1,1,1,1,1] (also remainingWeight=5) gives each of its
   5 cells 20%, so the 3 cells "under" Description sum to exactly 60%,
   matching it. Rounded to the nearest integer percentage point (not
   truncated), same rounding technique as the original formula. */
static int LsetChainPctWeighted(long remainingWeight, long thisWeight)
{
    long rightWeight;
    if (remainingWeight <= 0) return 0;
    rightWeight = remainingWeight - thisWeight;
    return (int) (((2L * rightWeight * 100L) + remainingWeight) / (2L * remainingWeight));
}

/* Builds a right-leaning chain of count-1 binary lset split nodes over
   cells[0..count-1] (already-built lset leaves/subtrees plus their
   weights, one per row or one per cell), splits typed splittype
   (lsetview_MakeHorz for a row's cells, lsetview_MakeVert for a
   table's rows) EXCEPT where an individual cell carries a nonzero
   fixedpx (see CellFixedPixelWidth/struct wleaf), which instead gets
   fixedsplittype (lsetview_MakeHorzFixed/MakeVertFixed -- the sibling
   type to splittype, pct reinterpreted as an absolute pixel bsize) for
   that one split. A fixed cell is always folded in as the LEFT/TOP
   child (see below), matching lpair_TOPFIXED's own convention
   (lpair.c:504-510: objsize[0]=bsize for TOPFIXED) -- and matching
   real markup order in every corpus example seen so far, where
   decoration/spacer cells precede real content.

   A fixed cell's own weight plays NO part in the proportional pool at
   all -- it's excluded from remainingWeight entirely, both in the
   initial seed and the fold loop below, so cells[count-1] being fixed
   doesn't corrupt the running total either. This is correct because
   lpair_ComputeSizesFromTotal (lpair.c:373-398) carves the fixed
   cell's literal pixels off FIRST, at runtime, and only ever hands
   "the rest" on to whatever's nested inside the other child -- there
   is no shared percentage basis for a fixed cell to participate in.
   Concretely, for a real row shaped [D1(fixed 1px), D2(fixed 10px),
   D3(fixed 4px), Content(proportional)]: the fold produces
   [D1|[D2|[D3|Content]]], each fixed split peeling off its own literal
   pixels in turn, with Content finally getting whatever's left after
   all three -- exactly real-browser table-auto-layout behavior for a
   handful of thin border/spacer columns beside open content, not an
   equal-ish 25% share for each the way pure colspan-weighting would
   have given them.

   Iterative (built tail-to-head with a plain for loop), NOT C
   recursion, unlike this file's nested-<table> recursion above (see
   htmlatk.h's own note on why that one is safe): a single pathological
   row could carry an arbitrarily large number of <td>s, so unlike
   table-nesting depth (bounded by markup structure) this chain's
   length is bounded only by document content, the same category of
   concern htmlpart.c/htmltext.c already use an explicit stack for --
   so this does too, just via a simple backwards loop rather than a
   heap-allocated work list, since the shape (fold right-to-left, no
   branching/backtracking) doesn't need one. On an allocation failure
   partway through, returns NULL and records st->hardfail (htmlatk.h's
   Returns-FALSE note); does not free the leaves/subtrees already
   folded in, same best-effort-on-OOM posture as this file's other
   growable buffers. */
/* A cell's own contribution to its chain's composed minwidth floor --
   deliberately just its own leaf/subtree's floor (nonzero only when
   that leaf is itself a table-rooted lset BuildLsetGrid previously
   stamped a minwidth onto -- a nested tableau table spliced or inlined
   into this cell), NOT cell->fixedpx.

   CORRECTION (2026-09-23, found live-testing -- the national-grid.html
   "large block of blank vertical space" bug): this used to be
   max(fixedpx, leaf->minwidth). fixedpx (CellFixedPixelWidth) is a
   purely LOCAL row-layout hint -- "give this one icon/spacer column
   its own pixel width when dividing up this row among its siblings"
   -- already applied for exactly that, independently, via
   cells[i].fixedpx directly in BuildLsetChain below (the fixedsplittype
   branch). It was never meant to answer the DIFFERENT, table-wide
   question BuildLsetGrid's own tableau-floor detection asks with this
   composed minwidth: "did the author declare a real pixel DESIGN width
   for this table, such that it's worth forcing a horizontal scrollbar
   rather than reflowing?" Folding fixedpx into that signal meant ANY
   row with so much as one icon <td> (CellFixedPixelWidth's sole-image
   heuristic, e.g. a 81px logo -> fixedpx=87 with ICONCELL_WIDTH_PAD)
   got treated as if its enclosing table had declared an 87px design
   floor -- confirmed live: National Grid's icon+notice header row (the
   81px logo beside the "schedule an appointment" paragraph) composed
   minwidth=87 purely from the icon, propagated up through
   TextMaxEmbeddedLsetMinwidth into an entirely unrelated outer table,
   which then got wrapped in lsetscrollview and had its real content
   forced to lay out at ~87px wide -- collapsing that paragraph into a
   ~2800px-tall crushed column that reads as a huge blank gap. Genuine
   tableau floors (a real `<table width=NNN>` or a nested tableau table
   inlined via the sole-nested-table fast path/TextMaxEmbeddedLsetMinwidth)
   still flow through leaf->minwidth untouched -- only the false-positive
   icon/spacer-fixedpx contribution is excluded. */
static long CellMinwidth(struct wleaf *cell)
{
    return cell->leaf->minwidth;
}

static struct lset *BuildLsetChain(struct wleaf *cells, long count, int splittype, int fixedsplittype, struct hax_state *st)
{
    struct lset *rest;
    long i;
    long remainingWeight;
    long restMinwidth, restFixed;
    int usePx, nprop;

    if (count <= 0) return NULL;
    /* A trailing run of fixed cells (a right-hand gutter/border, or a
       rowspan spacer placeholder) can't be folded in as left children
       like the rest: the proportional split just before it would give
       it pct=0, i.e. no width at all. bookrack.html's outer frame is
       [1|10|4|content|4|10|1] px, and its right three columns vanished,
       leaving content flush against the right edge. Split the run off
       as one right-fixed node holding their summed width instead. */
    if (fixedsplittype == lsetview_MakeHorzFixed && count > 1 && cells[count - 1].fixedpx > 0) {
        long k = count - 1, px = 0;
        while (k > 0 && cells[k - 1].fixedpx > 0) --k;
        if (k > 0) {
            struct lset *prefix, *suffix, *node;
            for (i = k; i < count; ++i) px += cells[i].fixedpx;
            prefix = BuildLsetChain(cells, k, splittype, fixedsplittype, st);
            suffix = BuildLsetChain(cells + k, count - k, splittype, fixedsplittype, st);
            node = (struct lset *) class_NewObject("lset");
            if (!prefix || !suffix || !node) { st->hardfail = 1; return NULL; }
            node->nobar = node->noseam = node->autoheight = 1;
            node->type = lsetview_MakeHorzFixedRight;
            node->pct = (int) px;
            /* The run's pixels count once the row has a real minwidth
               (see FIXEDMINWIDTH below). */
            node->minwidth = (prefix->minwidth > 0)
                ? prefix->minwidth + ((suffix->minwidth > px) ? suffix->minwidth : px)
                : suffix->minwidth;
            node->left = (struct dataobject *) prefix;
            node->right = (struct dataobject *) suffix;
            return node;
        }
    }
    /* Proportional cells that all declare a pixel width split by those
       widths, as a browser does, rather than equally: bookrack.html's
       review cards are a width=150 cover cell beside a width=140 text
       cell in a 290px table, and an even split gave the cover's 150px
       of content only 145px, clipping its right edge. */
    usePx = 1; nprop = 0;
    for (i = 0; i < count; ++i)
        if (cells[i].fixedpx <= 0) { ++nprop; if (cells[i].px <= 0) usePx = 0; }
    if (nprop < 2) usePx = 0;
#define CHAINWEIGHT(c) (usePx ? (c).px : (c).weight)
    rest = cells[count - 1].leaf;
    remainingWeight = (cells[count - 1].fixedpx > 0) ? 0 : CHAINWEIGHT(cells[count - 1]);
    restMinwidth = CellMinwidth(&cells[count - 1]);
    /* A side-by-side row's fixed cells add their pixels to its
       minwidth, but only once some cell gives the row a real minwidth
       (a tableau floor). bookrack.html's 640px body sits in a
       [1|10|4|content|4|10|1] frame whose minwidth left out those 30px,
       so the scroller gave the content cell 30px less than it needed
       and clipped the banner and icons at its right edge. A row with
       no floor still gets none: an icon's fixed width must not make
       its table scroll (see CellMinwidth). restMinwidth stays the
       cells' own minwidths; restFixed sums what the fixed cells' widths
       add beyond those. */
#define FIXEDEXTRA(c, m) (((c).fixedpx > (m)) ? (c).fixedpx - (m) : 0)
#define FIXEDMINWIDTH(m, f) (((m) > 0) ? (m) + (f) : 0)
    restFixed = (splittype == lsetview_MakeHorz) ? FIXEDEXTRA(cells[count - 1], restMinwidth) : 0;
    for (i = count - 2; i >= 0; --i) {
        struct lset *node = (struct lset *) class_NewObject("lset");
        long thisMinwidth;
        if (!node) { st->hardfail = 1; return NULL; }
        /* A real browser never draws a resize bar between table cells
           -- lset/lpair's divider line is an ATK layout-tool artifact
           with no HTML equivalent, so every split this renderer builds
           suppresses it (nobar, added 2026-08-19 to lset.ch/lpair.ch;
           this was National Grid header issue (2), the visually noisy
           divider lines lpair drew between the 5 social icons). */
        node->nobar = 1;
        /* A real browser never leaves a gap between adjacent cells
           either -- lpair's always-on 1px seam (lpair_NOSEAM, added
           2026-09-26 to lset.ch/lpair.ch; found live as a stray line/
           band between a colored card and its own background). */
        node->noseam = 1;
        /* No vcenter (lpair_VCENTER): as of 2026-09-27 (roadmap.md
           item 10) every cell gets the full row height, so its
           background reaches the bottom of the row as in a browser,
           and each leaf places its own content by the cell's valign
           instead (lset.ch's valign, set in BuildLsetCell). VCENTER
           shrank the shorter child's whole rectangle, background
           included, and could only center. */
        /* A stacked (lsetview_MakeVert) split built by this function
           gives its top child (obj[0]/left, i.e. cells[i].leaf here)
           its own real desired height instead of an equal/weighted
           share of the stack (lpair_AUTOHEIGHT, lpair.ch/lpair.c
           2026-08-20) -- see BuildLsetLeafFromFloatTable below, the
           only caller that builds a MakeVert chain here so far. Inert
           for a side-by-side (MakeHorz) split, same as vcenter being
           inert for MakeVert -- unconditional here matches both. */
        node->autoheight = 1;
        if (cells[i].fixedpx > 0) {
            node->type = fixedsplittype;
            node->pct = (int) cells[i].fixedpx; /* a pixel bsize here, not a percentage -- see lsetview_MakeHorzFixed's comment in lsetv.ch */
        } else {
            long thisWeight = CHAINWEIGHT(cells[i]);
            remainingWeight += thisWeight;
            node->type = splittype;
            node->pct = LsetChainPctWeighted(remainingWeight, thisWeight);
        }
        thisMinwidth = CellMinwidth(&cells[i]);
        /* splittype (not fixedsplittype -- a fixed cell here still sits
           in the same side-by-side-vs-stacked arrangement as its
           siblings, see this split's own type assignment just above)
           decides sum vs. max: lsetview_MakeHorz cells sit side by side
           (this split's own natural width is the sum of both children's),
           lsetview_MakeVert cells stack top to bottom sharing the full
           width (the split's natural width is whichever child needs
           more, not their sum). Matches BuildLsetGrid's own row-stacking
           use of this same function. */
        if (splittype == lsetview_MakeHorz) {
            restMinwidth += thisMinwidth;
            restFixed += FIXEDEXTRA(cells[i], thisMinwidth);
            node->minwidth = FIXEDMINWIDTH(restMinwidth, restFixed);
        } else {
            node->minwidth = (thisMinwidth > restMinwidth) ? thisMinwidth : restMinwidth;
            restMinwidth = node->minwidth;
        }
        node->left = (struct dataobject *) cells[i].leaf;
        node->right = (struct dataobject *) rest;
        rest = node;
    }
    /* count==1: the loop above never ran (nothing to fold against), so
       rest is still cells[0].leaf itself, unchanged -- stamp its
       composed minwidth directly rather than leaving it at whatever it
       already carried (0 for a plain leaf; this still correctly folds
       in a lone fixed-pixel cell's own commitment, see CellMinwidth). */
    if (count == 1) rest->minwidth = restMinwidth;
    return rest;
#undef FIXEDMINWIDTH
#undef FIXEDEXTRA
#undef CHAINWEIGHT
}

/* CORRECTION (2026-09-22, found live-testing): BuildLsetGrid's row-
   combining (below) originally reused BuildLsetChain above to fold
   ALL of a table's rows into one MakeVert-stacked tree -- but
   BuildLsetChain's fold is a LINEAR right-leaning chain, one lset/
   lpair level per row. For a real newsletter with dozens of rows
   (bookrack.html), that's dozens of C stack frames deep on every
   layout/redraw pass (DesiredSize and FullUpdate both recurse down
   the whole chain) -- confirmed live via a macOS crash report
   (runapp-2026-09-22-225138.ips): 71 total stack frames, the
   dominant pattern a recursive DoFullUpdate/lpair__FullUpdate pair
   repeating many times, crashing (SIGSEGV) partway down in unrelated-
   looking color-allocation code -- a classic deep-recursion/stack-
   pressure signature, not a logic bug in the crash site itself. This
   builds the SAME set of rows into a genuinely BALANCED binary tree
   instead -- depth O(log2 count) rather than O(count) -- so even a
   hundred-row table only adds ~7 stack levels, not 100. Rows don't
   need BuildLsetChain's percentage/weight cascading at all: every
   node this builds sets autoheight (matching BuildLsetChain's own
   MakeVert nodes), which makes each child size to its own natural
   height regardless of pct/weight -- so pct here is an arbitrary
   constant, never consulted for real layout math. */
static struct lset *BuildLsetBalancedVertStack(struct wleaf *cells, long lo, long hi, struct hax_state *st)
{
    struct lset *node, *left, *right;
    long mid;
    if (hi - lo == 1) return cells[lo].leaf;
    mid = lo + (hi - lo) / 2;
    left = BuildLsetBalancedVertStack(cells, lo, mid, st);
    right = BuildLsetBalancedVertStack(cells, mid, hi, st);
    if (!left || !right) { st->hardfail = 1; return NULL; }
    node = (struct lset *) class_NewObject("lset");
    if (!node) { st->hardfail = 1; return NULL; }
    node->nobar = 1;
    node->noseam = 1;
    node->autoheight = 1;
    node->type = lsetview_MakeVert;
    node->pct = 50;
    node->minwidth = (left->minwidth > right->minwidth) ? left->minwidth : right->minwidth;
    node->left = (struct dataobject *) left;
    node->right = (struct dataobject *) right;
    return node;
}

/* A leaf with real content but no text of its own to hold -- used to
   pad a row out to the table's shared column count (ComputeTableGrid)
   when that row's own cells' colspans don't sum to it, so alignment
   across rows holds even for a genuinely ragged/shorter row rather
   than letting its real cells silently stretch to fill 100% and drift
   out of alignment with its neighbors. Always attaches a real (empty)
   "text" object rather than leaving dobj==NULL, same reasoning as
   BuildLsetCell's own empty-cell fix below (lsetview__DesiredSize's
   forwarding fix only applies when self->child exists). */
static struct lset *MakeFillerLeaf(struct hax_state *st)
{
    struct lset *leaf = (struct lset *) class_NewObject("lset");
    struct text *ct;
    if (!leaf) { st->hardfail = 1; return NULL; }
    ct = (struct text *) class_NewObject("text");
    if (ct) {
        leaf->dobj = (struct dataobject *) ct;
        strcpy(leaf->viewname, dataobject_ViewName((struct dataobject *) ct));
        strcpy(leaf->dataname, "text");
    } else {
        st->hardfail = 1;
    }
    return leaf;
}

/* Builds one <td>/<th>'s lset leaf: an "lset" object with no left/right
   (a leaf, per Gate 1's finding that dobj/left/right are mutually
   exclusive -- lsetv.c's dolink() branches on "ls->left && ls->right"
   vs. makeview(), never both) and, for any cell (empty or not), a
   fresh "text" dataobject attached via plain field assignment (Gate 1
   section 1.4: leaf->dobj = obj; strcpy(leaf->viewname,
   dataobject_ViewName(obj)); -- no lset_InsertObject call, it only
   constructs a *fresh* empty object by class name, not attach an
   existing one) that this module's own htmlatk_Render() recurses into
   -- "a cell is just another dataobject, rich content included," the
   same real-ATK-precedent design this whole module is grounded in
   (see htmlatk.h's judgment-call log) -- nested <table>s/<img>s/nested
   <table>s-that-themselves-route-to-lset all fall out for free as
   ordinary content of that recursive call.

   CORRECTION, found live 2026-08-16 (wdc: clicking into the large
   blank gaps between blocks highlighted a big black selection zone --
   "as if we missed eliminating an empty text zone"): this originally
   left an empty cell (CellIsEmpty) as a bare leaf with
   dobj==NULL/viewname=="", modeled on table_EmptyCell's zero-overhead
   philosophy -- lsetv.c's makeview() does decline to create a child
   view for an empty viewname (confirmed by reading it: `if (lv &&
   *lv!='\0' ...)`), so self->child stays NULL. That's exactly the
   case lsetview__DesiredSize's own fix (added earlier this session,
   see htmlatk.h's judgment-call log) does NOT cover -- its forwarding
   condition is `self->mode != lsetview_IsSplit && self->child`, and a
   bare empty leaf never has a self->child at all, so it unconditionally
   falls through to lpair's original, still-broken fallback (echo the
   asked-for height, capped at 256px) regardless of that fix. Real
   marketing email is full of near-invisible spacer/padding rows
   (confirmed throughout revival/tests/html-synth/), so this gap hit
   constantly and compounded into exactly the reported symptom: large
   blank areas that are still real, clickable, selectable view
   rectangles (an oversized region under a leaf with no real content to
   fill it) -- not literally eliminated the way this comment's original
   claim assumed. table/spread's own empty-cell path is unaffected by
   any of this (spread's row-height computation has never gone through
   lsetview at all); this is lset-path-specific. Fix: always attach a
   real (possibly zero-length) "text" object, even for an empty cell,
   so self->child is never NULL and lsetview__DesiredSize's fix always
   applies -- an empty text view's own natural height is small/correct
   (the same as any other blank line in this renderer, never a
   reported bug), which is exactly the minimal-footprint behavior
   table_EmptyCell's zero-overhead design was trying to approximate a
   different way; this trades a few bytes of always-allocated "text"
   dataobject per empty cell for actually working correctly, a trade
   worth making given lset's structural limitation.

   SECOND CORRECTION, found live 2026-08-16 -- wdc read this exact
   generated datastream by hand (revival/render_test.ez) and asked the
   right question directly: "Is something deciding that to have an
   lset embedded in a text object that it needs to be wrapped in a
   text?" Yes -- this always wraps a cell's content in a fresh "text"
   object and recurses, even when that cell's ENTIRE content is
   nothing but one nested <table> that itself routes to the lset path.
   For the extremely common real-mail case of a <td> that exists
   purely to hold a nested layout table, that produces a real,
   traceable, unnecessary chain: text -> (one embedded view) -> lset
   -> text -> (one embedded view) -> lset -> ... one extra
   text/lsetview level per nesting, for content that has no text of
   its own to hold. Confirmed by hand-tracing render_test.ez's actual
   bytes: the document's first row (a blank spacer) was
   text[outer]->lset[row]->text[cell]->lset[nested-row]->text[empty],
   five objects deep for what is semantically one blank cell. Fixed:
   when a cell's only real child (skipping whitespace-only text) is a
   single <table> (originally gated on "doesn't need the table/spread
   fallback" via TableNeedsGridFallback -- that whole function and the
   fallback it gated are gone as of later the same day, see this
   section's header comment, so this check is now unconditional),
   build that nested table's own rows first; if it resolves to exactly
   one row (the common case after row
   coalescing above), attach that row directly as this leaf's own
   dobj/viewname -- no "text" wrapper at all. A nested table that
   still has multiple rows after coalescing has no single object to
   attach this way (a cell can only hold one dataobject), so it falls
   through to the general text-wrapping path below unchanged, same as
   before this fix. Whether this also explains the persisting reports
   of oversized rendering for deeply-nested chains is NOT yet
   confirmed -- but reducing real, unnecessary nesting depth is a
   correct simplification on its own regardless of that open question. */
static int NodeIsSoleNestedTable(const struct htmlnode *td, const struct htmlnode **outTable)
{
    const struct htmlnode *c;
    const struct htmlnode *found = NULL;
    for (c = td->children; c; c = c->next) {
        if (htmlpart_IsText(c)) {
            long i;
            for (i = 0; i < c->textlen; ++i)
                if (!is_collapsible_space((unsigned char) c->text[i])) return 0;
            continue;
        }
        if (!htmlpart_IsElement(c) || strcmp(c->tag, "table") != 0) return 0;
        if (found) return 0; /* more than one real element child */
        found = c;
    }
    if (!found) return 0;
    *outTable = found;
    return 1;
}

/* Returns a positive pixel width if td should get a FIXED (not
   proportional) width in its row's lset split, else 0.

   ONLY an empty spacer/border <td> (NodeIsVisuallyEmpty) whose own
   width="N" IS the real intended size qualifies -- there's no content
   to expand it past that, so trusting it literally is safe, AND it's
   always small (a border/spacer strip, realistically never more than
   a few tens of pixels), so it can never plausibly exceed a real
   window's available width on its own. Confirmed against a real
   fixture (The Book Rack, 2026-08-17): a <td width="1" bgcolor="..."
   style="font-size:0px"/> border-color strip sitting next to real
   content was previously getting an equal ~25% share alongside three
   other cells in the same row, instead of the ~1px it actually is.

   REJECTED, live-tested and reverted same day: also giving a fixed
   width to a <td> whose only content is a nested <table> with its own
   explicit width="N" (the common "outer <td width=1> wraps a real
   width=640 table" idiom). That's a fundamentally different case --
   the value can be large (a full content column, easily 600px+) --
   and lpair's TOPFIXED sizeform (lsetview_MakeHorzFixed) has no
   graceful-degrade behavior: lpair_ComputeSizesFromTotal's
   objcvt[0]=min(totalsize,bsize) correctly caps the fixed side when
   the window is narrower than requested, but objcvt[1] (whatever
   comes after it in that row) gets totalsize-objcvt[0], which can be
   exactly 0 -- and a zero-width rectangle is treated as empty and
   skipped from view_FullUpdate entirely, along with everything nested
   inside it. Confirmed live via lpair.c/lsetv.c instrumentation
   (revival/render_test.ez in a ~500px-wide ez window against this
   fixture's real 640px content column): DoFullUpdate showed
   objsize[0]=640 objcvt[0]=407 objcvt[1]=0, rightBottomObject
   rect(w=-1,h=-1) empty=1 -- exactly the "three bars then nothing"
   symptom wdc reported live, in both messages and ez. A real window
   narrower than a newsletter's declared content width is completely
   ordinary, not an edge case. Leaving this case on its EXISTING
   proportional/colspan-weighted default (unchanged from before this
   whole feature) instead achieves the same practical outcome when
   there's room -- a lone weight-1 cell with nothing else of substance
   in its row still gets ~100% of whatever's available -- but degrades
   gracefully (shrinks to fit) instead of an all-or-nothing collapse
   when there isn't.

   Percentage widths are not handled here (see ParseFixedPixelWidth) --
   resolving one needs a container width not available at construction
   time. A text-bearing cell with no explicit sizing signal at all
   keeps the existing equal/colspan-weighted default; guessing an
   intrinsic content width is out of scope, same as it always was. */
#define ICONCELL_MAXFIXEDPX 120

/* A cell's lset column gets sized to EXACTLY an icon's own pixel
   width (FloatTableSoleImageWidth), but the actual content inside it
   is a "text" object rendered via textview, and textview.c's own
   textview__LineRedraw *unconditionally* reserves EBX (2px, textv.c)
   on each side when computing its drawable width (xs =
   textview_GetLogicalWidth(self) - 2*bx) -- even for a bare,
   decoration-free cell wrapper never meant to be edited. That's core,
   widely-shared ATK text-layout code (used by every textview in every
   app), not something to touch for one HTML-rendering edge case,
   so the fix lives here instead: pad the column past the icon's own
   width by enough to cover textview's reservation. Live-traced
   2026-08-20 (both drawtxtv.c and textv.c instrumented temporarily)
   against two independent real icons -- the gas-meter icon (81px
   native) and National Grid's 30px social-row icons -- and both
   measured the SAME real shortfall: exactly 6 fewer pixels than the
   fixedpx column requested by the time the image was actually drawn
   (81->75, 30->24), consistent with 2*EBX plus a couple of pixels
   consumed elsewhere in the line before the image is reached. 6 is
   used directly (not derived from EBX symbolically) since the exact
   remaining pixel or two beyond 2*EBX wasn't fully traced to a single
   line, and this value is confirmed correct against real fixture
   icons rather than computed from firstprinciples.

   2026-11-15: htmllinkview now sets its embedded side margin to 0
   (htmllinkv.c, EMBEDDED_TEXT_XMARGIN below), so the 2*EBX part is
   gone; what remains is the untraced couple of pixels. */
#define ICONCELL_WIDTH_PAD 2
static void CellCssPadding(const struct htmlnode *td, long pad[4]);

/* The pixel width a cell's column must give it: CellContentFixedWidth
   plus the cell's horizontal CSS padding and its table's cellpadding,
   which BuildLsetCell both apply inside the column. Without the CSS
   padding, The Economist's social icons (32px images in cells padded
   0 8px) were clipped to 16px (2026-11-14); without cellpadding,
   bookrack's 24px header icons (cellpadding 2) lost 2px (2026-11-15). */
static long CellContentFixedWidth(const struct htmlnode *td);
static int TableCellPadding(const struct htmlnode *tablenode);
static long CellFixedPixelWidth(const struct htmlnode *td, const struct htmlnode *tablenode)
{
    long w = CellContentFixedWidth(td), pad[4];
    if (w <= 0) return w;
    CellCssPadding(td, pad);
    return w + pad[1] + pad[3] + 2 * TableCellPadding(tablenode);
}

static long CellContentFixedWidth(const struct htmlnode *td)
{
    long w;

    if (NodeIsVisuallyEmpty(td)) {
        w = ParseFixedPixelWidth(htmlpart_GetAttr(td, "width"));
        if (w > 0) return w;
    }
    /* A <td> whose only real content is one appropriately-sized <img>
       (the same shape FloatTableSoleImageWidth was written to detect
       for the floated-pair icon column, see its own header comment)
       gets the same treatment here: a real browser sizes such a cell
       to the image's own width, not a proportional share of the row,
       so an icon doesn't get clipped by ordinary percentage-split
       rounding the way it can when several of these sit side by side
       (found live 2026-08-20 -- National Grid's 5-icon social row,
       each cell an equal-weight <td> wrapping one <img width="30">,
       had at least one icon losing its rightmost column of pixels to
       exactly this rounding, same underlying mechanism as the
       gas-meter-icon fix above, just via BuildLsetChain's plain
       equal-weight path instead of TryPairFloatedTables).

       Capped to icon-scale widths ONLY -- unlike a spacer cell (always
       small by definition, NodeIsVisuallyEmpty above), a lone <img>
       can just as easily be a full-width banner or divider, and
       lpair_TOPFIXED has no graceful-degrade (same "shrinks the row
       sibling toward 0" risk already documented and rejected for
       nested tables above, just reached via a raw image instead of a
       wrapped table). Found live 2026-08-20: National Grid's 350px
       "Blue Brand Line" divider sits in the very next <tr> beside
       that same 5-icon table (two <td>s, one per image) -- giving it
       an uncapped fixed width starved its row sibling and squeezed
       every icon in the table down with it. Real icon widths seen in
       the corpus so far top out at 81px (the gas-meter icon);
       ICONCELL_MAXFIXEDPX leaves headroom for that without reaching
       into banner/divider territory. */
    w = FloatTableSoleImageWidth(td);
    if (w > 0 && w <= ICONCELL_MAXFIXEDPX) return w + ICONCELL_WIDTH_PAD;
    return 0;
}

/* A cell's declared pixel width (width= or CSS width), plus its
   horizontal CSS padding as for CellFixedPixelWidth; 0 if it has none.
   Used only to proportion a row (struct wleaf's px), never as a fixed
   column. */
static long CellDeclaredPixelWidth(const struct htmlnode *td)
{
    long w = ParseFixedPixelWidth(htmlpart_GetAttr(td, "width")), pad[4];
    if (w <= 0) {
        char *cw = htmlpart_GetStyleProp(td, "width");
        if (cw) { w = ParseFixedPixelWidth(cw); free(cw); }
    }
    if (w <= 0) return 0;
    CellCssPadding(td, pad);
    return w + pad[1] + pad[3];
}

/* A <td>'s content isn't always inlined directly as this cell's own
   lset leaf (see BuildLsetCell's sole-nested-table fast path below) --
   when it isn't (ordinary text content, or a nested table complex
   enough to need its own real row-view(s)), that content gets rendered
   into a plain "text" object via htmlatk_RenderAmbient and embedded as
   view(s) INSIDE it, the same general mechanism RenderTableAsLset uses
   for the top-level message body. A nested tableau table embedded this
   way has its own correctly-composed minwidth sitting on ITS OWN lset
   root -- but that root is now several objects removed from the CELL's
   own wrapping leaf (buried inside this text object as an embedded
   view, not exposed as a field), so it would otherwise be silently
   lost from this cell's contribution to ITS OWN row's minwidth
   composition (BuildLsetChain's CellMinwidth only ever looks at
   cells[i].leaf->minwidth directly). Found live 2026-09-20 testing
   bookrack.html against the new tableau row-combining logic: a
   correctly-composed minwidth as high as 600 was visible several
   levels deep in the htmlatktest.test dump, but the table's own
   embedded root -- several BuildLsetCell general-path levels up --
   still showed 0. This walks t's embedded views (same per-character
   environment_View walk htmlatktest.c's own DumpViews/table-finder
   already uses to locate embedded objects -- a plain per-character
   loop rather than GetNextChange's run-length optimization, since a
   view occupies exactly one character and this is only ever run over
   one <td>'s own short cell text, not a whole message body) and
   returns the largest minwidth found on any directly-embedded lset --
   mirroring BuildLsetGrid's own stacked-rows-take-the-max rule, since
   multiple embedded views within one cell's text are themselves
   stacked vertically, line after line, not side by side. */
/* The left and right margin a cell's textview keeps around embedded
   content: textv.c's EBX is 2, but htmllinkview sets it to 0
   (htmllinkv.c), as a browser cell has none. */
#define EMBEDDED_TEXT_XMARGIN 0

static long TextMaxEmbeddedLsetMinwidth(struct text *t)
{
    long i, tlen, best = 0;
    if (!t) return 0;
    tlen = text_GetLength(t);
    for (i = 0; i < tlen; ++i) {
        struct environment *env = environment_GetInnerMost(t->rootEnvironment, i);
        if (env && env->type == environment_View && env->data.viewref) {
            struct dataobject *dob = env->data.viewref->dataObject;
            if (dob && strcmp(class_GetTypeName(dob), "lset") == 0) {
                long mw = ((struct lset *) dob)->minwidth;
                if (mw > best) best = mw;
            }
        }
    }
    /* The text holding the lset is wider by its own margins: without
       them, Book Rack's 640px banner table, exactly filled by a 600px
       image and cellpadding 20, lost its right edge (2026-11-15). */
    return (best > 0) ? best + 2 * EMBEDDED_TEXT_XMARGIN : 0;
}

/* Resolves ONE node's own declared background color (roadmap.md item
   2), preferring style="background-color:...;" (already filtered
   through htmlpart.c's hp_style_props allowlist) over the legacy
   bgcolor="..." attribute (added to htmlpart.c's attr_allowed for
   table/td/th/tr alongside this feature) when a node somehow has both
   -- CSS wins the cascade in a real browser too. Both forms are run
   through CssColorToX11 (rgb()/rgba() -> "#rrggbb"; a plain hex or
   named color passes through unchanged) so lset->bgcolor always holds
   something X11's color lookup can take directly. Returns 1 and fills
   outbuf if a color was found, else 0 (outbuf untouched) -- the common
   case, so callers should only act on a nonzero return. Generic over
   node type -- used directly on a <td>/<th>, and by
   CellBgColorX11Cascaded below on that cell's ancestor <tr>/<table>
   too, since HTML lets any of the three declare it. */
static int NodeOwnBgColorX11(const struct htmlnode *td, char *outbuf, size_t outbufsz)
{
    char *sv;
    const char *resolved;

    sv = htmlpart_GetStyleProp(td, "background-color");
    if (sv) {
        resolved = CssColorToX11(sv, outbuf, outbufsz);
        if (resolved && resolved != outbuf) {
            strncpy(outbuf, resolved, outbufsz - 1);
            outbuf[outbufsz - 1] = '\0';
        }
        free(sv);
        return resolved != NULL;
    }
    sv = (char *) htmlpart_GetAttr(td, "bgcolor");
    if (sv && *sv) {
        char tmp[16];
        resolved = CssColorToX11(sv, tmp, sizeof(tmp));
        if (resolved) {
            strncpy(outbuf, resolved, outbufsz - 1);
            outbuf[outbufsz - 1] = '\0';
            return 1;
        }
    }
    return 0;
}

/* Whether any of these nodes, or their descendants, is a <table>.
   Recursion is bounded by markup depth. */
static int NodesContainTable(const struct htmlnode *n)
{
    for (; n; n = n->next) {
        if (!htmlpart_IsElement(n)) continue;
        if (strcmp(n->tag, "table") == 0) return 1;
        if (NodesContainTable(n->children)) return 1;
    }
    return 0;
}

/* The background a 1x1 wrapper table paints: its cell's own color,
   else the table's. See hax_state's ambient. */
static int WrapperBgColor(const struct htmlnode *table, const struct htmlnode *cell, char *outbuf, size_t outbufsz)
{
    return NodeOwnBgColorX11(cell, outbuf, outbufsz) || NodeOwnBgColorX11(table, outbuf, outbufsz);
}

/* The ambient a flattened wrapper table pushes for its content: its
   color, its cell's side padding plus its own (The Economist's
   masthead cell, padding 12px, drew its logo and date against the
   column's edges, 2026-11-15), and the side its cell's align= or
   text-align places a shrink-to-fit table on (ContentSide: LinkedIn's
   align="middle" button cells, 2026-11-16). Returns 0, pushing
   nothing, when it has none of these. */
static void CellCssPadding(const struct htmlnode *td, long pad[4]);
static void TableCssPadding(const struct htmlnode *table, long pad[4]);
static int CellContentSide(const struct htmlnode *td);
static int WrapperAmbient(const struct htmlnode *table, const struct htmlnode *cell, struct hax_ambient *a)
{
    long pad[4], tpad[4];
    char *ta = htmlpart_GetStyleProp(cell, "text-align");
    if (!WrapperBgColor(table, cell, a->bg, sizeof(a->bg))) a->bg[0] = '\0';
    CellCssPadding(cell, pad);
    TableCssPadding(table, tpad);
    a->padleft = pad[3] + tpad[3];
    a->padright = pad[1] + tpad[1];
    a->maxwidth = 0;
    a->halign = lset_HALIGN_NONE;
    a->side = (ta || htmlpart_GetAttr(cell, "align")) ? CellContentSide(cell) : lset_HALIGN_NONE;
    free(ta);
    return a->bg[0] != '\0' || a->padleft > 0 || a->padright > 0 || a->side != lset_HALIGN_NONE;
}

/* Where a shrink-to-fit table goes: by the nearest flattened wrapper
   cell that sets a side, else by the cell being rendered. Each cell
   renders in a walk of its own, so the ambients are all inside it. */
static int ContentSide(struct hax_state *st)
{
    int i;
    for (i = st->ambientDepth - 1; i >= 0; --i)
        if (st->ambient[i].side != lset_HALIGN_NONE) return st->ambient[i].side;
    return CellContentSide(st->cell);
}

/* A <td>/<th> with no background of its own inherits one from its row
   or table, the same cascade a real browser applies when a template
   paints its background once at the <table>/<tr> level instead of
   repeating it on every cell -- confirmed a real, present case, not
   hypothetical: revival/tests/bookrack.html has two such tables (the
   page-wrapper and the content-wrap), neither repeating its bgcolor on
   any child cell. tr may be NULL (BuildLsetCell's sole-nested-table
   recursion doesn't always have the immediate row in hand); tableNode
   is always real. Cell wins over row wins over table, same order a
   real browser resolves it. */
static int CellBgColorX11Cascaded(const struct htmlnode *td, const struct htmlnode *tr,
                                   const struct htmlnode *tableNode, char *outbuf, size_t outbufsz)
{
    if (NodeOwnBgColorX11(td, outbuf, outbufsz)) return 1;
    if (tr && NodeOwnBgColorX11(tr, outbuf, outbufsz)) return 1;
    if (tableNode && NodeOwnBgColorX11(tableNode, outbuf, outbufsz)) return 1;
    return 0;
}

/* Does this source <tr> resolve to any background color at all, via
   the same cell->row->table cascade CellBgColorX11Cascaded uses for a
   real cell? Used only by BuildLsetGrid's blank-row-drop loop to
   decide whether dropping a blank spacer row sitting between this row
   and its neighbor would fuse two differently-colored (or colored/
   colorless) sections together. Returns the first real cell's
   resolved color -- a row's cells could in principle cascade to
   different colors from each other, but that's not the common real-
   mail case and isn't needed for this boundary check. */
static int RowEffectiveBgColor(const struct htmlnode *tr, const struct htmlnode *tableNode, char *outbuf, size_t outbufsz)
{
    const struct htmlnode *td;
    for (td = tr->children; td; td = td->next) {
        if (!htmlpart_IsElement(td)) continue;
        if (!NodeIsCell(td)) continue;
        if (CellBgColorX11Cascaded(td, tr, tableNode, outbuf, outbufsz)) return 1;
    }
    return 0;
}

/* Does this one cell declare a real (non-zero, non-"none") border of
   its own? A "same color on both sides" match isn't actually enough
   to say a blank spacer row is safe to drop (see the blank-row-drop
   loop's own comment) -- bookrack.html's book-review cards are each
   their own independently bordered box (`style="border-bottom: 4px
   solid #B6D4D6;" bgcolor="#E2EFF0"`, found live 2026-09-26, wdc's own
   screenshot: two same-colored E2EFF0 cards were rendering as one
   seamless blue block with no visible gap where a divider belongs)
   even though consecutive cards happen to share the same bgcolor --
   a real browser still paints a visible seam between them because
   each bordered box is its own independent element, not a single
   continuous painted region the way our same-color check assumed. */
static int NodeHasVisibleBorderEdge(const struct htmlnode *td)
{
    char *v = htmlpart_GetStyleProp(td, "border-bottom");
    int has;
    if (!v) return 0;
    has = !(strcmp(v, "0") == 0 || strcmp(v, "none") == 0 || strncmp(v, "0px", 3) == 0);
    free(v);
    return has;
}

/* Does any real cell in this row declare its own visible border? See
   NodeHasVisibleBorderEdge. */
static int RowHasVisibleBorder(const struct htmlnode *tr)
{
    const struct htmlnode *td;
    for (td = tr->children; td; td = td->next) {
        if (!htmlpart_IsElement(td)) continue;
        if (!NodeIsCell(td)) continue;
        if (NodeHasVisibleBorderEdge(td)) return 1;
    }
    return 0;
}

/* Paints `color` onto every LEAF in this subtree that doesn't already
   carry a more specific color of its own -- a SPLIT node's own
   bgcolor field is never consulted by anything (lsetv.c's makeview(),
   the only reader, only ever runs for a leaf being given a real child
   view; a split has no view of its own to paint, just two panes), so
   "this whole card is colored" has to mean "every real leaf inside it
   is," not just a color sitting unused on the split root. Needed by
   BuildLsetGrid's row-splice below: when a row's sole cell wraps a
   nested table and gets discarded in favor of splicing that nested
   table's own rows in directly (see that splice's own comment), the
   discarded cell's bgcolor has nowhere left to live unless it's
   pushed down into what's left -- confirmed live, Book Rack's book-
   review cards (<td bgcolor="#EEF0D0"> wrapping a 2-row nested table):
   without this, the splice silently dropped the card's own background
   entirely, same failure mode as the trivial-wrapper peel in
   BuildLsetCell already had to guard against, just one level of
   nesting further out. Recursion is bounded by markup depth, not
   document size, same reasoning as every other tree-walk in this
   file.

   A colored leaf's own content isn't always just character runs,
   though -- BuildLsetCell's general path renders a cell's content into
   a plain "text" object (ct) via htmlatk_RenderAmbient, and THAT walk
   can itself embed a further nested lset view (a floated image beside
   flowing text, another table, ...) as one character position inside
   ct, entirely separate from this node's own left/right. The
   split-tree walk above never reaches it, so without descending into
   it too, a color set on this leaf would stop exactly at its own
   boundary and never reach whatever's actually embedded inside it --
   confirmed live 2026-09-25, Book Rack's "FEATURED TITLES" card (<td
   bgcolor="#E2EFF0"> wrapping ambient content that itself embeds a
   floated-cover-image-plus-text sub-layout): the outer leaf correctly
   got bgcolor=#E2EFF0, but every leaf of the embedded sub-layout
   stayed bgcolor=(none), rendering as a patchwork of colored and white
   rectangles instead of one cohesive tinted card. Mutually recursive
   with ApplyBgColorToTextEmbeds below (forward-declared here) -- same
   "bounded by markup, not document size" reasoning; a real document
   can only nest tables so many times before the source itself runs
   out. */
static void ApplyBgColorToTextEmbeds(struct text *t, const char *color);
static void ApplyBgColorRecursive(struct lset *node, const char *color)
{
    if (!node) return;
    if (node->left || node->right) {
        ApplyBgColorRecursive((struct lset *) node->left, color);
        ApplyBgColorRecursive((struct lset *) node->right, color);
        return;
    }
    if (!node->bgcolor[0]) {
        strncpy(node->bgcolor, color, sizeof(node->bgcolor) - 1);
        node->bgcolor[sizeof(node->bgcolor) - 1] = '\0';
    }
    /* What's inside takes this leaf's color, which may be its own: a
       table nested in LinkedIn's white card stays white under the
       gray body color (2026-11-14). */
    color = node->bgcolor;
    if (node->dobj && strcmp(class_GetTypeName(node->dobj), "text") == 0)
        ApplyBgColorToTextEmbeds((struct text *) node->dobj, color);
    /* CenteredRowLeaf's wrapper holds its row as an lset dobj. */
    if (node->dobj && strcmp(class_GetTypeName(node->dobj), "lset") == 0)
        ApplyBgColorRecursive((struct lset *) node->dobj, color);
}

/* Same per-character embedded-view scan TextMaxEmbeddedLsetMinwidth
   (above) already uses to find a cell's own nested lset view(s) --
   see its comment for why a plain per-character loop, not
   GetNextChange's run-length optimization, is the right tool here
   (only ever run over one cell's own short text, never a whole
   message body). */
static void ApplyBgColorToTextEmbeds(struct text *t, const char *color)
{
    long i, tlen;
    if (!t) return;
    tlen = text_GetLength(t);
    for (i = 0; i < tlen; ++i) {
        struct environment *env = environment_GetInnerMost(t->rootEnvironment, i);
        if (env && env->type == environment_View && env->data.viewref) {
            struct dataobject *dob = env->data.viewref->dataObject;
            if (dob && strcmp(class_GetTypeName(dob), "lset") == 0)
                ApplyBgColorRecursive((struct lset *) dob, color);
        }
    }
}

static struct lset *CenteredRowLeaf(struct lset *row, long width, struct hax_state *st);

/* A CSS pixel length ("600px", "600", "600px !important"), or 0. */
static long CssPixelLength(const char *v)
{
    long n;
    char *end;
    if (!v) return 0;
    n = strtol(v, &end, 10);
    if (end == v || n <= 0) return 0;
    if (strncasecmp(end, "px", 2) == 0) end += 2;
    while (*end == ' ' || *end == '\t') ++end;
    if (*end != '\0' && *end != '!') return 0;
    return n;
}

/* Whether a <div> is a block worth carrying into the tables inside it
   (hax_state's ambient): a background color, or a pixel max-width.
   The Economist wraps its whole message in <div style="max-width:
   600px; margin: 0 auto; background-color: #0D0D0D"> (2026-09-28): a
   dark 600px column, centered by the auto margins. Without auto
   margins the column sits at the left. */
static int DivAmbient(const struct htmlnode *div, struct hax_ambient *a)
{
    char *sv;
    a->bg[0] = '\0';
    a->maxwidth = 0;
    a->halign = lset_HALIGN_LEFT;
    a->padleft = a->padright = 0;
    a->side = lset_HALIGN_NONE;
    if (!NodeOwnBgColorX11(div, a->bg, sizeof(a->bg))) a->bg[0] = '\0';
    sv = htmlpart_GetStyleProp(div, "max-width");
    if (sv) { a->maxwidth = CssPixelLength(sv); free(sv); }
    sv = htmlpart_GetStyleProp(div, "margin");
    if (sv) { if (value_contains_ci(sv, "auto")) a->halign = lset_HALIGN_CENTER; free(sv); }
    return a->bg[0] != '\0' || a->maxwidth > 0;
}

/* Gives a table row about to be embedded the blocks it sits in
   (hax_state's ambient): the innermost background fills its uncolored
   cells, and the innermost max-width narrows it to that column,
   wrapped in a leaf (CenteredRowLeaf) that places it. The wrapper's
   own margins outside the column take the background of the blocks
   outside that one, if any. Returns the row to embed. */
/* Whether any enclosing block (hax_state's ambient) has a color. */
static int AmbientHasBg(const struct hax_state *st)
{
    int i;
    for (i = 0; i < st->ambientDepth; ++i)
        if (st->ambient[i].bg[0]) return 1;
    return 0;
}

static struct lset *ApplyAmbient(struct hax_state *st, struct lset *row)
{
    int i, k = -1, rowbg = -1;
    long padl = 0, padr = 0;
    for (i = st->ambientDepth - 1; i >= 0; --i) {
        if (st->ambient[i].bg[0]) { ApplyBgColorRecursive(row, st->ambient[i].bg); rowbg = i; break; }
    }
    /* Flattened wrappers' side padding, all of it inside the column,
       in the innermost color. */
    for (i = 0; i < st->ambientDepth; ++i) {
        padl += st->ambient[i].padleft;
        padr += st->ambient[i].padright;
    }
    if (padl > 0 || padr > 0) {
        struct lset *pl = CenteredRowLeaf(row, 0, st);
        if (pl != row) {
            pl->halign = lset_HALIGN_NONE;
            pl->padleft = (int) padl;
            pl->padright = (int) padr;
            if (pl->minwidth > 0) pl->minwidth += padl + padr;
            if (rowbg >= 0) {
                strncpy(pl->bgcolor, st->ambient[rowbg].bg, sizeof(pl->bgcolor) - 1);
                pl->bgcolor[sizeof(pl->bgcolor) - 1] = '\0';
            }
            row = pl;
        }
    }
    for (i = st->ambientDepth - 1; i >= 0; --i) {
        if (st->ambient[i].maxwidth > 0) { k = i; break; }
    }
    if (k >= 0) {
        struct lset *leaf = CenteredRowLeaf(row, st->ambient[k].maxwidth, st);
        if (leaf != row) {
            leaf->halign = st->ambient[k].halign;
            for (i = k - 1; i >= 0; --i) {
                if (st->ambient[i].bg[0]) {
                    strncpy(leaf->bgcolor, st->ambient[i].bg, sizeof(leaf->bgcolor) - 1);
                    leaf->bgcolor[sizeof(leaf->bgcolor) - 1] = '\0';
                    break;
                }
            }
            /* The leaf's margins hold two colors when the row is
               narrower than the column: outside the column, the
               color outside it (The Economist's #f2f2f2 body); inside,
               the column's own (its dark #0D0D0D div), which needs a
               full-width leaf of its own around the row. With one
               leaf, light bands showed between the footer blocks
               (2026-11-14). */
            if (leaf->bgcolor[0] && rowbg >= k
                && strcasecmp(leaf->bgcolor, st->ambient[rowbg].bg) != 0) {
                struct lset *col = CenteredRowLeaf(row, st->ambient[k].maxwidth, st);
                if (col != row) {
                    col->halign = lset_HALIGN_NONE;
                    col->contentwidth = 0;
                    strncpy(col->bgcolor, st->ambient[rowbg].bg, sizeof(col->bgcolor) - 1);
                    col->bgcolor[sizeof(col->bgcolor) - 1] = '\0';
                    leaf->dobj = (struct dataobject *) col;
                }
            }
            row = leaf;
        }
    }
    return row;
}

/* A tiny font for the line holding a table row. A view inserted in
   text hangs below the baseline (view__GetOrigin's default originY of
   0), so its line still reserves the font's whole ascent above it: a
   band of the message's white background above every row, ~13px at
   the body font. Invisible on a white page, but on The Economist's
   dark one every row was striped off from the next (2026-09-28).
   Having the row sit on the baseline instead (a GetOrigin at its
   bottom edge) removed the band entirely but broke paging: textview
   tells a line holding a tall view by its height exceeding its text
   height (textv.c's DoUpdate), and National Grid's footer became
   unreachable with <space>. The tiny font left a 1-2px band; the row
   now also gets lset.ch's toporigin, a small origin that covers the
   remaining ascent without hiding the line's tall view from paging. */
#define ROWLINE_POINTSIZE 1

/* Embeds one table row (or a floated pair, or a floated-image block)
   at st->pos on a line of its own, ending that line. */
static void InsertRowView(struct hax_state *st, struct lset *row)
{
    long start;
    const char *viewname;
    row = ApplyAmbient(st, row);
    row->toporigin = 1;
    /* Only the outermost embedding gets the scrollable wrapper -- see
       RenderTableAsLset's row loop and hax_state's `nested`. */
    viewname = (row->minwidth > 0 && !st->nested) ? "lsetscrollview" : dataobject_ViewName((struct dataobject *) row);
    start = st->pos;
    text_AlwaysAddView(st->dest, st->pos, (char *) viewname, (struct dataobject *) row);
    ++st->pos;
    text_AlwaysInsertCharacters(st->dest, st->pos, "\n", 1);
    ++st->pos;
    pending_push(st, PointSizeStyleFor(ROWLINE_POINTSIZE), start, 2);
    st->trailingNL = 1;
    st->anyContent = 1;
    st->spacePending = 0;
}

/* Gives every line of views alone (spaces aside) the row line's tiny
   font, as InsertRowView gives a row's, over text [from, st->pos). An
   image hangs below the baseline as a row does, so an image alone in
   a cell sat a whole font ascent lower than a browser puts it, on the
   baseline: LinkedIn's logo 18px, bookrack's covers 19px (2026-11-16).
   A line with text keeps that text's own ascent. Run after
   ApplyPendingStyles and wrapped directly, so the tiny font is
   innermost even over a span of exactly the same text: a cell holding
   only its image, under its table's font-size, kept that size, and
   bookrack's buy buttons sat 19px low in 44px rows. */
static void SettleViewLines(struct hax_state *st, long from)
{
    struct text *t = st->dest;
    long ls = from, i, end = st->pos;
    while (ls < end) {
        int views = 0, other = 0;
        for (i = ls; i < end && text_GetChar(t, i) != '\n'; ++i) {
            struct environment *env;
            long c = text_GetChar(t, i);
            if (c == ' ') continue;
            env = environment_GetInnerMost(t->rootEnvironment, i);
            if ((c & 0xFF) == 0xFF && env && env->type == environment_View) ++views;
            else { ++other; break; }
        }
        while (i < end && text_GetChar(t, i) != '\n') ++i;
        if (views > 0 && !other
            && !environment_WrapStyle(t->rootEnvironment, ls, (i < end ? i + 1 : i) - ls,
                                      PointSizeStyleFor(ROWLINE_POINTSIZE)))
            st->hardfail = 1;
        ls = i + 1;
    }
}

/* An HTML cell's CSS padding per side, in pixels: the padding
   shorthand (one to four lengths, in CSS's top, right, bottom, left
   order), then padding-top/-right/-bottom/-left. Only pixel lengths
   count. Newsletter templates space their sections this way; The
   Economist leaves 48px below each one (2026-11-14). */
static void CellCssPadding(const struct htmlnode *td, long pad[4])
{
    static const char * const sides[4] = { "padding-top", "padding-right", "padding-bottom", "padding-left" };
    char *sv;
    int i;
    pad[0] = pad[1] = pad[2] = pad[3] = 0;
    if (!td) return;
    sv = htmlpart_GetStyleProp(td, "padding");
    if (sv) {
        long v[4];
        int k = 0;
        char *p = sv;
        while (k < 4) {
            char tok[32];
            int len = 0;
            while (*p == ' ' || *p == '\t') ++p;
            if (!*p || *p == '!') break;
            while (*p && *p != ' ' && *p != '\t') {
                if (len < (int) sizeof(tok) - 1) tok[len++] = *p;
                ++p;
            }
            tok[len] = '\0';
            v[k++] = CssPixelLength(tok);
        }
        if (k == 1) { pad[0] = pad[1] = pad[2] = pad[3] = v[0]; }
        else if (k == 2) { pad[0] = pad[2] = v[0]; pad[1] = pad[3] = v[1]; }
        else if (k == 3) { pad[0] = v[0]; pad[1] = pad[3] = v[1]; pad[2] = v[2]; }
        else if (k == 4) { pad[0] = v[0]; pad[1] = v[1]; pad[2] = v[2]; pad[3] = v[3]; }
        free(sv);
    }
    for (i = 0; i < 4; ++i) {
        sv = htmlpart_GetStyleProp(td, sides[i]);
        if (sv) { pad[i] = CssPixelLength(sv); free(sv); }
        if (pad[i] > 200) pad[i] = 200;
    }
}

/* A table's own CSS padding, as CellCssPadding reads it, except that a
   table with border-collapse: collapse has none, per CSS. Templates
   often set collapse; LinkedIn's and National Grid's padded tables
   don't (2026-11-16). */
static void TableCssPadding(const struct htmlnode *table, long pad[4])
{
    char *bc = htmlpart_GetStyleProp(table, "border-collapse");
    int collapse = bc && strncasecmp(bc, "collapse", 8) == 0;
    if (bc) free(bc);
    if (collapse) pad[0] = pad[1] = pad[2] = pad[3] = 0;
    else CellCssPadding(table, pad);
}

/* A CSS border on one side (prop is border-top, -right, -bottom or
   -left), or else the border shorthand ("1px solid #808080"): returns
   its width in pixels, 0 for none, and copies its color into color
   (gray if it names none). */
static long CssBorderSide(const struct htmlnode *n, const char *prop, char *color, size_t sz)
{
    char *sv = htmlpart_GetStyleProp(n, prop);
    if (!sv) sv = htmlpart_GetStyleProp(n, "border");
    if (!sv) {
        /* the longhands, as LinkedIn writes its buttons' borders */
        char *bw = htmlpart_GetStyleProp(n, "border-width");
        char *bs = htmlpart_GetStyleProp(n, "border-style");
        char *bc = htmlpart_GetStyleProp(n, "border-color");
        if (bs) {
            size_t len = strlen(bs) + (bw ? strlen(bw) : 1) + (bc ? strlen(bc) : 0) + 3;
            sv = (char *) malloc(len);
            if (sv) sprintf(sv, "%s %s %s", bw ? bw : "1px", bs, bc ? bc : "");
        }
        free(bw); free(bs); free(bc);
    }
    char *p;
    long width = 1;
    int styled = 0;
    if (!sv) return 0;
    strncpy(color, "#808080", sz - 1);
    color[sz - 1] = '\0';
    for (p = sv; *p; ) {
        char tok[64];
        int len = 0;
        while (*p == ' ' || *p == '\t') ++p;
        if (!*p || *p == '!') break;
        while (*p && *p != ' ' && *p != '\t') {
            if (len < (int) sizeof(tok) - 1) tok[len++] = *p;
            ++p;
        }
        tok[len] = '\0';
        if (isdigit((unsigned char) tok[0])) width = CssPixelLength(tok);
        else if (strcasecmp(tok, "thin") == 0) width = 1;
        else if (strcasecmp(tok, "medium") == 0) width = 3;
        else if (strcasecmp(tok, "thick") == 0) width = 5;
        else if (strcasecmp(tok, "none") == 0 || strcasecmp(tok, "hidden") == 0) width = 0;
        else if (strcasecmp(tok, "solid") == 0 || strcasecmp(tok, "dashed") == 0
                 || strcasecmp(tok, "dotted") == 0 || strcasecmp(tok, "double") == 0
                 || strcasecmp(tok, "groove") == 0 || strcasecmp(tok, "ridge") == 0
                 || strcasecmp(tok, "inset") == 0 || strcasecmp(tok, "outset") == 0) styled = 1;
        else if (tok[0] == '#') {
            /* #rrggbbaa: X has no alpha, keep #rrggbb */
            if (len == 9) tok[7] = '\0';
            strncpy(color, tok, sz - 1);
            color[sz - 1] = '\0';
        }
        else if (isalpha((unsigned char) tok[0])) {
            strncpy(color, tok, sz - 1);
            color[sz - 1] = '\0';
        }
    }
    free(sv);
    return styled ? width : 0;
}

/* Embeds a thin row of solid color (or, with color empty, of the
   surrounding ambient background) px pixels tall: a rule for an <hr>
   or a table's CSS border-top/bottom, or a spacer for a flattened
   wrapper cell's vertical padding. ATK draws no borders, so a border
   becomes a row of its own between the rows above and below it. A row
   line can't be shorter than its small font, about 2px, so a thinner
   rule comes out 2px. */
#define RULE_MINHEIGHT 2
#define HR_MARGIN 8	/* a default <hr>'s 0.5em margin, as Thunderbird draws it */
static void InsertRuleRow(struct hax_state *st, const char *color, long px)
{
    struct lset *leaf;
    if (px <= 0) return;
    leaf = MakeFillerLeaf(st);
    if (!leaf) return;
    if (color && *color) {
        strncpy(leaf->bgcolor, color, sizeof(leaf->bgcolor) - 1);
        leaf->bgcolor[sizeof(leaf->bgcolor) - 1] = '\0';
    }
    leaf->fixedheight = (px < RULE_MINHEIGHT) ? RULE_MINHEIGHT : px;
    EnsureLineBreak(st);
    InsertRowView(st, leaf);
}

/* A table's or flattened cell's CSS border on one side (border-top or
   border-bottom), as a rule row. */
static void InsertTableBorder(struct hax_state *st, const struct htmlnode *table, const char *prop)
{
    char color[32];
    long px = CssBorderSide(table, prop, color, sizeof(color));
    if (px > 0) InsertRuleRow(st, color, px);
}

/* Stacks a rule px pixels tall, in color, above or below body inside
   an lset tree. There it needs no text line of its own, so unlike
   InsertRuleRow it can be exactly px tall. */
static struct lset *StackRule(struct hax_state *st, struct lset *body, const char *color, long px, int below)
{
    struct lset *rule, *node;
    if (!body || px <= 0) return body;
    rule = MakeFillerLeaf(st);
    node = (struct lset *) class_NewObject("lset");
    if (!rule || !node) return body;
    strncpy(rule->bgcolor, color, sizeof(rule->bgcolor) - 1);
    rule->bgcolor[sizeof(rule->bgcolor) - 1] = '\0';
    rule->fixedheight = px;
    node->nobar = node->noseam = node->autoheight = 1;
    node->type = lsetview_MakeVert;
    node->pct = 50;
    node->minwidth = body->minwidth;
    node->left = (struct dataobject *) (below ? body : rule);
    node->right = (struct dataobject *) (below ? rule : body);
    return node;
}

/* Puts a rule px pixels wide, in color, at body's left or right, as a
   fixed-width column. The rule leaf reports a height of 1 so it never
   makes the row taller; a side-by-side split gives it the full row
   height anyway. */
static struct lset *StackSideRule(struct hax_state *st, struct lset *body, const char *color, long px, int right)
{
    struct lset *rule, *node;
    if (!body || px <= 0) return body;
    rule = MakeFillerLeaf(st);
    node = (struct lset *) class_NewObject("lset");
    if (!rule || !node) return body;
    strncpy(rule->bgcolor, color, sizeof(rule->bgcolor) - 1);
    rule->bgcolor[sizeof(rule->bgcolor) - 1] = '\0';
    rule->fixedheight = 1;
    node->nobar = node->noseam = 1;
    node->type = right ? lsetview_MakeHorzFixedRight : lsetview_MakeHorzFixed;
    node->pct = (int) px;
    node->minwidth = body->minwidth > 0 ? body->minwidth + px : 0;
    node->left = (struct dataobject *) (right ? body : rule);
    node->right = (struct dataobject *) (right ? rule : body);
    return node;
}

/* A table's or cell's CSS left and right borders, as side rules. */
static struct lset *StackSides(struct hax_state *st, struct lset *body, const struct htmlnode *n)
{
    char color[32];
    long px;
    if ((px = CssBorderSide(n, "border-left", color, sizeof(color))) > 0)
        body = StackSideRule(st, body, color, px, 0);
    if ((px = CssBorderSide(n, "border-right", color, sizeof(color))) > 0)
        body = StackSideRule(st, body, color, px, 1);
    return body;
}

/* A table's or cell's CSS top and bottom borders, stacked as rules. */
static struct lset *StackTopBottom(struct hax_state *st, struct lset *body, const struct htmlnode *n, int top, int bottom)
{
    char color[32];
    long px;
    if (top && (px = CssBorderSide(n, "border-top", color, sizeof(color))) > 0)
        body = StackRule(st, body, color, px, 0);
    if (bottom && (px = CssBorderSide(n, "border-bottom", color, sizeof(color))) > 0)
        body = StackRule(st, body, color, px, 1);
    return body;
}

/* All four CSS borders of a table or cell around body: the sides
   first, so the top and bottom rules span the corners. */
static struct lset *StackBorders(struct hax_state *st, struct lset *body, const struct htmlnode *n)
{
    return StackTopBottom(st, StackSides(st, body, n), n, 1, 1);
}

/* A node's CSS border-radius in pixels, 0 for none. Only the first
   length counts, as all four corners alike. 50% or more (a circle or
   a pill) becomes a radius larger than any box, which lsetv.c clamps
   to half the box's smaller side. */
#define RADIUS_FULL 9999
static long CssBorderRadius(const struct htmlnode *n)
{
    char *sv = htmlpart_GetStyleProp(n, "border-radius"), *end;
    long r;
    if (!sv) return 0;
    r = strtol(sv, &end, 10);
    if (end == sv || r <= 0) r = 0;
    else if (*end == '%') r = (r >= 50) ? RADIUS_FULL : 0;
    else if (*end && *end != ' ' && strncasecmp(end, "px", 2) != 0) r = 0;
    if (r > RADIUS_FULL) r = RADIUS_FULL;
    free(sv);
    return r;
}

/* Rounds a leaf's corners when n has a border-radius (lset.ch's
   radius). A border that's the same on all four sides is drawn along
   the curve instead of as square strips, and 1 is returned so the
   caller doesn't stack those strips around the leaf as well. A border
   that differs by side keeps its strips and square corners. */
static int RoundableBorder(const struct htmlnode *n, long *bw, char *color, size_t sz)
{
    static const char * const sides[4] = { "border-top", "border-right", "border-bottom", "border-left" };
    char c[4][32];
    long w[4];
    int i;
    if (CssBorderRadius(n) <= 0) return 0;
    for (i = 0; i < 4; ++i) w[i] = CssBorderSide(n, sides[i], c[i], sizeof(c[i]));
    for (i = 1; i < 4; ++i)
        if (w[i] != w[0] || (w[0] > 0 && strcmp(c[i], c[0]) != 0)) return 0;
    *bw = w[0];
    strncpy(color, c[0], sz - 1);
    color[sz - 1] = '\0';
    return 1;
}

static int RoundLeaf(struct lset *leaf, const struct htmlnode *n)
{
    char color[32];
    long bw;
    if (!RoundableBorder(n, &bw, color, sizeof(color))) return 0;
    leaf->radius = (int) CssBorderRadius(n);
    if (bw <= 0) return 0;
    leaf->borderwidth = (int) bw;
    strcpy(leaf->bordercolor, color);
    if (leaf->minwidth > 0) leaf->minwidth += 2 * bw;
    return 1;
}

/* Whether a table's own border is drawn rounded (RoundTable) rather
   than stacked into its rows as square strips. */
static int TableIsRound(const struct htmlnode *table)
{
    char color[32];
    long bw;
    return table && RoundableBorder(table, &bw, color, sizeof(color));
}

/* A rounded table's rows as one body: its corners are drawn by a
   single leaf around them all (RoundTable), so they can't be inserted
   row by row. */
static void JoinTableRows(struct hax_state *st, struct lsetvec *rows)
{
    struct wleaf *cells;
    struct lset *body;
    long j;
    if (rows->count < 2) return;
    cells = (struct wleaf *) calloc(rows->count, sizeof(*cells));
    if (!cells) { st->hardfail = 1; return; }
    for (j = 0; j < rows->count; ++j) cells[j].leaf = rows->items[j];
    body = BuildLsetBalancedVertStack(cells, 0, rows->count, st);
    free(cells);
    if (!body) return;
    rows->items[0] = body;
    rows->count = 1;
}

/* A table's body, its rows joined (JoinTableRows), wrapped in a leaf
   of its own that carries the table's border-radius and border
   (RoundLeaf): its four border strips (StackBorders) leave no one view
   owning the corners. The Economist's "Vote in the poll" button
   (2026-11-16). NULL when the table isn't round (TableIsRound). */
static struct lset *RoundTable(struct hax_state *st, struct lset *body, const struct htmlnode *table)
{
    struct lset *leaf;
    if (!TableIsRound(table)) return NULL;
    leaf = CenteredRowLeaf(body, 0, st);
    if (leaf == body) return NULL;
    leaf->halign = lset_HALIGN_NONE;
    RoundLeaf(leaf, table);
    return leaf;
}

/* A table's own CSS padding around one of its rows, inside its
   borders: the sides on every row, the top on the first and the bottom
   on the last, in the table's background when it has one (else the
   cell's, cascaded later). LinkedIn's py-2 tables hold their headlines
   16px clear this way (2026-11-16). */
static struct lset *TablePadRow(struct hax_state *st, struct lset *row, const struct htmlnode *table, int top, int bottom)
{
    char bg[32];
    long pad[4];
    TableCssPadding(table, pad);
    if (!NodeOwnBgColorX11(table, bg, sizeof(bg))) bg[0] = '\0';
    row = StackSideRule(st, row, bg, pad[3], 0);
    row = StackSideRule(st, row, bg, pad[1], 1);
    if (top) row = StackRule(st, row, bg, pad[0], 0);
    if (bottom) row = StackRule(st, row, bg, pad[2], 1);
    return row;
}

/* A table body with the table's own border: rounded when it can be,
   else square strips stacked around it. */
static struct lset *TableBorders(struct hax_state *st, struct lset *body, const struct htmlnode *table)
{
    struct lset *round = RoundTable(st, body, table);
    return round ? round : StackBorders(st, body, table);
}

/* Whether a link is styled as a button: a background color or a
   visible border of its own. ATK can paint neither behind inline text,
   so RenderLinkButton draws it as a small box of its own. */
static int LinkIsButton(const struct htmlnode *a)
{
    char buf[32], color[32];
    if (NodeOwnBgColorX11(a, buf, sizeof(buf))) return 1;
    return CssBorderSide(a, "border-top", color, sizeof(color)) > 0
        || CssBorderSide(a, "border-left", color, sizeof(color)) > 0;
}

/* Rendering a button's own label must not box it again. */
static int LinkButtonDepth = 0;

/* Draws a button-styled link (The Economist's "Visit Insider hub",
   2026-11-14: an <a> with padding, a 2px border and a background) as a
   leaf of its own on a line of its own: the link rendered into it, as
   a cell's content is, with the link's background, padding and
   borders. Text can't be measured here, so the box's width is
   estimated from the label's length and font size; a browser shrinks
   it to fit exactly. Returns 0, inserting nothing, if it can't. */
#define BUTTON_CHAR_WIDTH_PCT 55

/* Whether a node's own CSS font-weight is bold, by the rule
   PushFormattingMarks applies: "bold"/"bolder" or 600 and up. */
static int CssIsBold(const struct htmlnode *n)
{
    char *sv = htmlpart_GetStyleProp(n, "font-weight");
    int bold = sv && (value_contains_ci(sv, "bold") || atoi(sv) >= 600);
    if (sv) free(sv);
    return bold;
}

/* Helvetica's advance widths for ' ' through '~', in thousandths of
   the font size (Adobe's AFM metrics), regular and bold: the sans
   face mail labels render in here. A fixed share per character
   wrapped LinkedIn's bold "Read more", which takes 82.7px at 16px
   against 79 estimated (2026-11-16). */
static const short HelvWidth[2][95] = {
    { 278,278,355,556,556,889,667,191,333,333,389,584,278,333,278,278,
      556,556,556,556,556,556,556,556,556,556,278,278,584,584,584,556,
      1015,667,667,722,722,667,611,778,722,278,500,667,556,833,722,778,
      667,778,722,667,611,722,667,944,667,667,611,278,278,278,469,556,
      333,556,556,500,556,556,278,556,556,222,222,500,222,833,556,556,
      556,556,333,500,278,556,500,722,500,500,500,334,260,334,584 },
    { 278,333,474,556,556,889,722,238,333,333,389,584,278,333,278,278,
      556,556,556,556,556,556,556,556,556,556,333,333,584,584,584,611,
      975,722,722,722,722,667,611,778,722,278,556,722,611,833,722,778,
      667,778,722,667,611,722,667,944,667,667,611,333,278,333,584,556,
      333,556,611,556,611,556,333,611,611,278,278,556,278,889,611,611,
      611,611,389,556,333,611,556,778,556,556,500,389,280,389,584 }
};

/* A label's text view needs a little room beyond its text's width:
   LinkedIn's "Read more" wrapped with 0.3px to spare (2026-11-16). */
#define LABEL_SLACK 4

/* The width of inline text in thousandths of its font size, spaces
   collapsed as InlineTextLength counts them, a trailing one included
   (*space says so). Bold by the node's or an ancestor's font-weight or
   a <b>/<strong>. A character outside ASCII counts as a full em, one per
   UTF-8 sequence, as it may come from a wider fallback font. */
static long InlineTextMilli(const struct htmlnode *n, int *space, int bold)
{
    long w = 0, k;
    for (; n; n = n->next) {
        if (htmlpart_IsText(n)) {
            for (k = 0; k < n->textlen; ++k) {
                unsigned char c = (unsigned char) n->text[k];
                if (is_collapsible_space(c)) {
                    if (!*space) { w += HelvWidth[bold][0]; *space = 1; }
                } else {
                    *space = 0;
                    if (c >= ' ' && c <= '~') w += HelvWidth[bold][c - ' '];
                    else if (c < 0x80 || c >= 0xC0) w += 1000;	/* a full em: the Economist's &rarr; comes from a fallback font */
                }
            }
        } else if (htmlpart_IsElement(n)) {
            int b = bold || strcmp(n->tag, "b") == 0 || strcmp(n->tag, "strong") == 0 || CssIsBold(n);
            w += InlineTextMilli(n->children, space, b);
        }
    }
    return w;
}

/* Whether any of these nodes is, or holds, an <img>. */
static int NodesHaveImg(const struct htmlnode *n)
{
    for (; n; n = n->next)
        if (htmlpart_IsElement(n)
            && (strcmp(n->tag, "img") == 0 || NodesHaveImg(n->children)))
            return 1;
    return 0;
}

/* A one-line label's text width in pixels, for a button sized to fit
   it (RenderLinkButton, TableLabelWidth): the larger of 55% of the
   font size per character (len) and Helvetica's own widths at the size
   drawn plus LABEL_SLACK. Font sizes are whole points, so 17px draws
   at 13pt, about 17.3px, and 14px at 11pt. Each alone wrapped a label:
   55% The Economist's "Watch now", the metrics at the CSS size its
   "Add to calendar" and LinkedIn's "Download for free" (2026-11-16).
   An image has no metrics, so text holding one gets the 55%. A real
   measurement at layout time would replace all of this; see
   roadmap.md. */
static long LabelTextWidth(const struct htmlnode *nodes, long len, long fontpx, int bold)
{
    long w = (len * fontpx * BUTTON_CHAR_WIDTH_PCT) / 100;
    if (!NodesHaveImg(nodes)) {
        int space = 1;
        long drawnpx1000 = ((fontpx * 3 + 2) / 4) * 4000 / 3;	/* px -> whole pt -> px, x1000 */
        long milli = InlineTextMilli(nodes, &space, bold), mw;
        if (space) milli -= HelvWidth[0][0];	/* a trailing space */
        mw = (milli * drawnpx1000 / 1000 + 999) / 1000 + LABEL_SLACK;
        if (mw > w) w = mw;
    }
    return w;
}

static int RenderLinkButton(struct hax_state *st, const struct htmlnode *a)
{
    struct htmlnode one = *a;
    struct lset *leaf, *body;
    struct text *ct;
    struct style *centerSt;
    char bg[32], *fs;
    long len = 0, fontpx = 14, pad[4], w;
    int hasBg = NodeOwnBgColorX11(a, bg, sizeof(bg));

    leaf = (struct lset *) class_NewObject("lset");
    ct = (struct text *) class_NewObject("text");
    if (!leaf || !ct) return 0;
    one.next = NULL;	/* just this link, not its siblings */
    centerSt = JustificationStyleFor(style_Centered);
    if (centerSt) text_SetGlobalStyle(ct, centerSt);
    SetNextRenderContext(st, hasBg ? bg : NULL, 0);
    ++LinkButtonDepth;
    if (!htmlatk_RenderAmbient(ct, 0, &one, NULL, NULL, NULL, st->resolver, st->resolverRock, &len, TRUE))
        st->hardfail = 1;
    --LinkButtonDepth;
    text_SetReadOnly(ct, TRUE);
    leaf->dobj = (struct dataobject *) ct;
    strcpy(leaf->viewname, "htmllinkview");
    strcpy(leaf->dataname, "text");
    if (hasBg) {
        strncpy(leaf->bgcolor, bg, sizeof(leaf->bgcolor) - 1);
        leaf->bgcolor[sizeof(leaf->bgcolor) - 1] = '\0';
    }
    CellCssPadding(a, pad);
    leaf->padtop = pad[0]; leaf->padright = pad[1];
    leaf->padbottom = pad[2]; leaf->padleft = pad[3];
    fs = htmlpart_GetStyleProp(a, "font-size");
    if (fs) { long px = CssPixelLength(fs); if (px > 0) fontpx = px; free(fs); }
    len = text_GetLength(ct);
    while (len > 0 && text_GetChar(ct, len - 1) == '\n') --len;
    w = LabelTextWidth(a->children, len, fontpx, CssIsBold(a)) + pad[1] + pad[3];
    body = RoundLeaf(leaf, a) ? leaf : StackBorders(st, leaf, a);
    {
        char color[32];
        w += CssBorderSide(a, "border-left", color, sizeof(color))
           + CssBorderSide(a, "border-right", color, sizeof(color));
    }
    {
        struct lset *box = CenteredRowLeaf(body, w, st);
        if (box != body) box->shrinkwidth = 1;	/* w is an estimate; measured once it can be */
        body = box;
    }
    if (body->left == NULL) body->halign = lset_HALIGN_LEFT;
    EnsureLineBreak(st);
    InsertRowView(st, body);
    return 1;
}

/* Whether a table or cell has a visible left or right border, which
   can't be drawn around text flowed into the surrounding text. */
static int HasSideBorder(const struct htmlnode *n)
{
    char color[32];
    return CssBorderSide(n, "border-left", color, sizeof(color)) > 0
        || CssBorderSide(n, "border-right", color, sizeof(color)) > 0;
}

/* A cell's valign (lset.ch's lset_VALIGN_*): the cell's own
   valign=, else its row's, else "middle", the browser default. HTML
   also allows valign="baseline", treated here as top. */
static int CellValign(const struct htmlnode *td, const struct htmlnode *tr)
{
    const char *v = htmlpart_GetAttr(td, "valign");
    if (!v && tr) v = htmlpart_GetAttr(tr, "valign");
    if (!v) return lset_VALIGN_MIDDLE;
    if (strcasecmp(v, "top") == 0 || strcasecmp(v, "baseline") == 0) return lset_VALIGN_TOP;
    if (strcasecmp(v, "bottom") == 0) return lset_VALIGN_BOTTOM;
    return lset_VALIGN_MIDDLE;
}

/* A <td>'s, <tr>'s or <table>'s pixel height (lset.ch's minheight):
   its CSS height in px, else its height="N"; 0 if none, a percentage
   or a keyword. Browsers treat it as a minimum. CSS height counts
   since 2026-11-16 (LinkedIn's 252px video box). */
static int NodeMinHeight(const struct htmlnode *n)
{
    char *sv = htmlpart_GetStyleProp(n, "height");
    long h = sv ? CssPixelLength(sv) : 0;
    free(sv);
    if (h <= 0) h = ParseFixedPixelWidth(htmlpart_GetAttr(n, "height"));
    return (h > 0 && h <= 4000) ? (int) h : 0;
}

static void RaiseMinHeight(struct lset *ls, int h)
{
    if (ls && h > ls->minheight) ls->minheight = h;
}

/* The pixel width of a <table align="center">: its own width="N", or,
   failing that, the summed widths of its one row when every cell has
   a fixed pixel width (CellFixedPixelWidth); 0 otherwise. Examples
   from bookrack.html: each Featured Titles card, width="560" centered
   in its colored cell; the review cards' Buy button, an 85px image
   cell beside a 95px spacer. */
static long CenteredFixedTableWidth(const struct htmlnode *tablenode)
{
    struct nodevec rows;
    const struct htmlnode *td;
    const char *a = htmlpart_GetAttr(tablenode, "align");
    long w = 0;
    if (!a || strcasecmp(a, "center") != 0) return 0;
    w = ParseFixedPixelWidth(htmlpart_GetAttr(tablenode, "width"));
    if (w > 0) return w;
    nodevec_init(&rows);
    CollectRows(tablenode, &rows);
    if (rows.count == 1) {
        for (td = rows.items[0]->children; td; td = td->next) {
            long px;
            if (!NodeIsCell(td)) continue;
            px = CellFixedPixelWidth(td, tablenode);
            if (px <= 0) { w = 0; break; }
            w += px;
        }
    }
    nodevec_free(&rows);
    return w;
}

/* Wraps a fixed-width row in a leaf that places it (lset.ch's
   halign/contentwidth, placed by lsetv.c's placechild), centered by
   default. lpair can split off a fixed width only at an edge, so a
   centered block needs the leaf to do it. Returns row itself if the
   wrapper can't be made. */
static struct lset *CenteredRowLeaf(struct lset *row, long width, struct hax_state *st)
{
    struct lset *leaf = (struct lset *) class_NewObject("lset");
    if (!leaf) { st->hardfail = 1; return row; }
    leaf->dobj = (struct dataobject *) row;
    strcpy(leaf->dataname, "lset");
    strcpy(leaf->viewname, "lsetview");
    leaf->halign = lset_HALIGN_CENTER;
    leaf->contentwidth = (int) width;
    leaf->minwidth = row->minwidth;
    return leaf;
}

/* Sizes and places the one lset standing in for a whole nested table
   (the sole content of cell td):
   - <table align="center"> of fixed width (CenteredFixedTableWidth)
     is centered;
   - a table with no width= at all is shrink-to-fit in a browser, as
     wide as its content, so when that content has a fixed width (a
     lone image, or all fixed-width cells) it gets that width, at the
     side td's own alignment puts it (left by default). bookrack.html's
     Featured Titles Buy button: <td valign="bottom"><table><tr><td
     align="center"><img width="110">, which a browser draws at the
     left, the inner align="center" having nothing to center within.
   A leaf places its own child; a split gets a wrapper leaf
   (CenteredRowLeaf). */
/* The characters of a node's text, whitespace runs counted as one, or
   -1 if it holds anything but inline text: a line break, an image, a
   table, a block, or a button link, which RenderLinkButton sizes as a
   box of its own. */
static long InlineTextLength(const struct htmlnode *n, int *space)
{
    static const char * const inl[] = { "a", "span", "b", "strong", "em", "i", "u", "font", "small", "big", "sup", "sub", NULL };
    long len = 0, k;
    int i;
    for (; n; n = n->next) {
        if (htmlpart_IsText(n)) {
            for (k = 0; k < n->textlen; ++k) {
                if (is_collapsible_space((unsigned char) n->text[k])) {
                    if (!*space) { ++len; *space = 1; }
                } else { ++len; *space = 0; }
            }
        } else if (htmlpart_IsElement(n)) {
            for (i = 0; inl[i] && strcmp(n->tag, inl[i]) != 0; ++i) ;
            if (!inl[i]) return -1;
            if (strcmp(n->tag, "a") == 0 && LinkIsButton(n)) return -1;
            k = InlineTextLength(n->children, space);
            if (k < 0) return -1;
            len += k;
        }
    }
    return len;
}

/* The width a shrink-to-fit table takes when it is one cell holding a
   short line of inline text, LinkedIn's outlined buttons (2026-11-15):
   the cell's declared pixel width if it has one (CellDeclaredPixelWidth,
   padding included), else its text's estimated width (LabelTextWidth)
   plus its padding; then its cellpadding and side borders. 0 for any
   other table. *estimated says the width is an estimate, so the box
   should be measured once it can be (lset.ch's shrinkwidth); a
   declared width is kept (LinkedIn's 390px button). */
#define LABEL_MAXCHARS 60

/* The estimated width of the button-styled link (LinkIsButton) that
   is a cell's only content, as RenderLinkButton sizes its box: label,
   padding and side borders; else 0.  Amazon's Track package button is
   a shrink-to-fit table whose one cell, yellow and rounded, holds such
   a link; unmeasured, the table spanned the column, which showed once
   the cell's background:#FFD916 was painted (2026-11-16). */
static long SoleButtonLinkWidth(const struct htmlnode *cell)
{
    const struct htmlnode *c, *a = NULL;
    long len, fontpx = 14, pad[4];
    int space = 1;
    char color[32], *fs;

    for (c = cell->children; c; c = c->next) {
        if (htmlpart_IsText(c) && TextIsAllSpace(c)) continue;
        if (a || !htmlpart_IsElement(c) || strcmp(c->tag, "a") != 0 || !LinkIsButton(c)) return 0;
        a = c;
    }
    if (!a) return 0;
    len = InlineTextLength(a->children, &space);
    if (len > 0 && space) --len;
    if (len <= 0 || len > LABEL_MAXCHARS) return 0;
    fs = htmlpart_GetStyleProp(a, "font-size");
    if (fs) { long px = CssPixelLength(fs); if (px > 0) fontpx = px; free(fs); }
    CellCssPadding(a, pad);
    return LabelTextWidth(a->children, len, fontpx, CssIsBold(a)) + pad[1] + pad[3]
        + CssBorderSide(a, "border-left", color, sizeof(color))
        + CssBorderSide(a, "border-right", color, sizeof(color));
}

static long TableLabelWidth(const struct htmlnode *tablenode, int *estimated)
{
    struct nodevec rows;
    const struct htmlnode *td, *cell = NULL;
    long w = 0, len, fontpx = 14, pad[4];
    int cells = 0, space = 1;
    char color[32], *fs;

    *estimated = 0;
    nodevec_init(&rows);
    CollectRows(tablenode, &rows);
    if (rows.count == 1)
        for (td = rows.items[0]->children; td; td = td->next)
            if (NodeIsCell(td)) { cell = td; ++cells; }
    nodevec_free(&rows);
    if (cells != 1) return 0;
    w = CellDeclaredPixelWidth(cell);
    if (w <= 0 && (w = SoleButtonLinkWidth(cell)) > 0) {
        CellCssPadding(cell, pad);
        w += pad[1] + pad[3];
        *estimated = 1;
    }
    if (w <= 0) {
        len = InlineTextLength(cell->children, &space);
        if (len > 0 && space) --len;	/* a trailing space */
        if (len <= 0 || len > LABEL_MAXCHARS) return 0;
        fs = htmlpart_GetStyleProp(cell, "font-size");
        if (fs) { long px = CssPixelLength(fs); if (px > 0) fontpx = px; free(fs); }
        CellCssPadding(cell, pad);
        w = LabelTextWidth(cell->children, len, fontpx, CssIsBold(cell)) + pad[1] + pad[3];
        *estimated = 1;
    }
    TableCssPadding(tablenode, pad);	/* the table's own (TablePadRow) */
    return w + pad[1] + pad[3] + 2 * TableCellPadding(tablenode)
        + CssBorderSide(cell, "border-left", color, sizeof(color))
        + CssBorderSide(cell, "border-right", color, sizeof(color));
}

/* Where a cell's align= or text-align places a shrink-to-fit table in
   it (lset.ch's halign): left by default. align="middle" isn't HTML,
   but browsers center by it (LinkedIn's 390px button). */
static int CellContentSide(const struct htmlnode *td)
{
    const char *a = td ? htmlpart_GetAttr(td, "align") : NULL;
    char *ta = td ? htmlpart_GetStyleProp(td, "text-align") : NULL;
    const char *how = ta ? ta : a;
    int side = lset_HALIGN_LEFT;
    if (how && (strcasecmp(how, "center") == 0 || strcasecmp(how, "middle") == 0))
        side = lset_HALIGN_CENTER;
    else if (how && strcasecmp(how, "right") == 0) side = lset_HALIGN_RIGHT;
    free(ta);
    return side;
}

static struct lset *CenterFixedTable(struct lset *ls, const struct htmlnode *tablenode,
                                     const struct htmlnode *td, struct hax_state *st)
{
    long w = CenteredFixedTableWidth(tablenode);
    int side = lset_HALIGN_CENTER, label = 0, shrink = 0;
    const char *tw = htmlpart_GetAttr(tablenode, "width");
    if (!ls) return ls;
    if (tw && strcasecmp(tw, "auto") == 0) tw = NULL;
    if (w <= 0 && !tw) {
        long img = FloatTableSoleImageWidth(tablenode);
        char *mw = htmlpart_GetStyleProp(tablenode, "max-width");
        w = (img > 0) ? img + ICONCELL_WIDTH_PAD : 0;
        /* A table with no width= but a CSS max-width, as a browser
           draws it: that wide (The Economist's 258px button). */
        if (w <= 0 && mw) w = CssPixelLength(mw);
        free(mw);
        if (w <= 0) {
            long m = LsetFixedContentWidth(ls);
            if (m > 0) w = m + ICONCELL_WIDTH_PAD;
        }
        if (w <= 0 && (w = TableLabelWidth(tablenode, &shrink)) > 0) label = 1;
        side = CellContentSide(td);
    }
    if (w <= 0) return ls;
    /* A rounded or colored label narrows as a whole, background and
       corners too, not just its text within them. An estimated label
       width is measured once the box can be (lset.ch's shrinkwidth). */
    if (ls->left != NULL || ls->radius > 0 || ls->borderwidth > 0 || (label && ls->bgcolor[0])) {
        struct lset *box = CenteredRowLeaf(ls, w, st);
        if (box != ls) box->shrinkwidth = shrink;
        if (box->left == NULL) box->halign = side;
        return box;
    }
    if (ls->halign == lset_HALIGN_NONE) {
        ls->halign = side;
        ls->contentwidth = (int) w;
        ls->shrinkwidth = shrink;
    }
    return ls;
}

/* A table's cellpadding="N", 0 if none. */
static int TableCellPadding(const struct htmlnode *tablenode)
{
    long p = ParsePositiveInt(tablenode ? htmlpart_GetAttr(tablenode, "cellpadding") : NULL, 0, 100);
    return (int) p;
}

/* Builds one <td>/<th>'s lset leaf and reports its WEIGHT (its own
   colspan value, default 1 -- see ComputeTableGrid's comment above for
   why weight, not a boolean/count, is what cross-row alignment needs)
   via *outWeight, and its FIXED PIXEL width (see CellFixedPixelWidth
   above), 0 if none, via *outFixedPx -- both set on every path through
   this function regardless of which branch actually builds the leaf.
   The two are independent/orthogonal: *outWeight still reflects this
   cell's real colspan even when *outFixedPx is also set, since
   ComputeTableGrid/cross-row alignment (colspan-based) and
   BuildLsetChain's fixed-vs-proportional split choice are unrelated
   concerns -- see BuildLsetChain's own comment. */
/* Whether ls is a split, or a leaf wrapping one (SpliceSoleTable's
   padding leaf, CenteredRowLeaf): BuildLsetCell's guard against
   folding a multi-cell row into one cell has to see through those. */
static int LsetHoldsSplit(struct lset *ls)
{
    while (ls && !ls->left && !ls->right && ls->dobj
           && strcmp(class_GetTypeName(ls->dobj), "lset") == 0)
        ls = (struct lset *) ls->dobj;
    return ls && (ls->left || ls->right);
}

/* Finishes the rows of a cell's sole nested table, spliced in place of
   the cell (BuildLsetCell's one-row case, BuildLsetGrid's row-level
   case), with what the cell and table would have given them, from the
   inside out as a browser draws it: the table's borders, then its
   centering in the cell, the cell's padding (cellpadding plus CSS, four
   sides), the cell's borders, and the cell's background under it all.
   One row also takes the cell's valign and both heights. The two
   splices each did part of this by hand and each dropped something
   (the outer cell's borders, its left and right padding, the table's
   height: html-mail-rendering-design.md, "Context across the build
   paths", 2026-11-14). */
static void SpliceSoleTable(struct hax_state *st, struct lsetvec *rows,
                            const struct htmlnode *cell, const struct htmlnode *tr,
                            const struct htmlnode *outerTable, const struct htmlnode *soleTable)
{
    char bg[32];
    int hasBg = CellBgColorX11Cascaded(cell, tr, outerTable, bg, sizeof(bg));
    long pad[4], cp = TableCellPadding(outerTable), j, last = rows->count - 1;
    if (rows->count == 0) return;
    if (TableIsRound(soleTable)) JoinTableRows(st, rows);
    CellCssPadding(cell, pad);
    if (rows->count == 1) {
        struct lset *row = rows->items[0];
        struct lset *box = TableBorders(st, TablePadRow(st, row, soleTable, 1, 1), soleTable);
        struct lset *L = box;
        /* The cell's padding goes outside the table's borders, so a
           bordered table (or a split) gets a leaf of its own to hold it;
           a plain leaf takes it directly, as before. */
        if (box != row || row->left != NULL) {
            L = CenteredRowLeaf(box, 0, st);
            L->halign = lset_HALIGN_NONE;
            L->contentwidth = 0;
        }
        L->valign = CellValign(cell, tr);
        RaiseMinHeight(L, NodeMinHeight(cell));
        RaiseMinHeight(L, NodeMinHeight(soleTable));
        L->padding += cp;
        L->padtop += pad[0]; L->padright += pad[1];
        L->padbottom += pad[2]; L->padleft += pad[3];
        /* The minimum width covers the padding too (as a browser's
           table width does: Book Rack's 560px cards in cellpadding-10
           cells need 580). */
        if (L->minwidth > 0) L->minwidth += 2 * cp + pad[1] + pad[3];
        rows->items[0] = StackBorders(st, CenterFixedTable(L, soleTable, cell, st), cell);
    } else {
        for (j = 0; j <= last; ++j) {
            struct lset *r = TablePadRow(st, rows->items[j], soleTable, j == 0, j == last);
            r = StackSides(st, r, soleTable);
            r = StackSideRule(st, r, "", pad[3] + cp, 0);
            r = StackSideRule(st, r, "", pad[1] + cp, 1);
            rows->items[j] = StackSides(st, r, cell);
        }
        rows->items[0] = StackTopBottom(st, rows->items[0], soleTable, 1, 0);
        rows->items[last] = StackTopBottom(st, rows->items[last], soleTable, 0, 1);
        rows->items[0] = StackRule(st, rows->items[0], "", pad[0] + cp, 0);
        rows->items[last] = StackRule(st, rows->items[last], "", pad[2] + cp, 1);
        rows->items[0] = StackTopBottom(st, rows->items[0], cell, 1, 0);
        rows->items[last] = StackTopBottom(st, rows->items[last], cell, 0, 1);
    }
    if (hasBg)
        for (j = 0; j <= last; ++j) ApplyBgColorRecursive(rows->items[j], bg);
}

static struct lset *BuildLsetCell(const struct htmlnode *td, const struct htmlnode *tr, const struct htmlnode *tableNode, struct hax_state *st, long *outWeight, long *outFixedPx)
{
    struct lset *leaf = (struct lset *) class_NewObject("lset");
    const struct htmlnode *soleTable;
    struct text *ct;
    char bgbuf[32];
    int hasBg;
    *outWeight = ParsePositiveInt(htmlpart_GetAttr(td, "colspan"), 1, 1000);
    *outFixedPx = CellFixedPixelWidth(td, tableNode);
    if (!leaf) { st->hardfail = 1; return NULL; }
    hasBg = CellBgColorX11Cascaded(td, tr, tableNode, bgbuf, sizeof(bgbuf));

    if (NodeIsSoleNestedTable(td, &soleTable)) {
        struct lsetvec innerRows;
        int savedHardfail = st->hardfail;
        int pushed = PushCellAmbient(st, hasBg, bgbuf);
        int built = BuildLsetGrid(soleTable, st, &innerRows);
        if (pushed) --st->ambientDepth;
        if (built && innerRows.count == 1
            && !LsetHoldsSplit(innerRows.items[0])) {
            /* inner is already a complete lset LEAF (not a split) for
               the nested table's one row -- i.e. that row itself has
               at most one real cell, so there's no side-by-side
               content of its own being hidden by inlining it. Use it
               AS this cell's leaf directly instead of wrapping it in
               the shell we speculatively allocated above (leaf->dobj
               = inner would produce a pointless lset-wrapping-an-lset
               pair for every single-cell nested table, and this
               spacer-table idiom is extremely common in real
               marketing HTML -- wdc caught this live in
               render_test.ez, 2026-08-16: the first two objects in
               the National Grid fixture were exactly this redundant
               pair around one empty spacer cell). *outWeight and
               *outFixedPx were already set above (from td's own
               colspan, and CellFixedPixelWidth -- which itself checks
               this same soleTable's own width= for exactly this case,
               see its comment) and are unaffected by which lset object
               we return.

               The innerRows.items[0]->left==NULL guard was added
               2026-08-18, after this original count==1-only version
               was found live-collapsing Book Rack's ENTIRE message
               into ONE embedded view (VIEW-AT count: 1 in
               htmlatktest.test dump) with 87 chained MakeHorz splits
               and zero MakeVert -- i.e. every section of the
               newsletter, each reached via exactly this idiom (a
               single-row nested table whose one row is itself a real
               decoration+content split, not a plain leaf), kept
               getting folded in as "just this cell's own content"
               instead of becoming its own separate row-view in
               RenderTableAsLset's per-line text flow (BuildLsetGrid's
               own header comment above explains why that per-line
               flow, not a second lset/lpair stacking layer, is how
               this renderer represents multiple rows). Since
               lpair__DesiredSize's side-by-side (VERTICAL) branch
               reports max(d0,d1) for its free dimension, chaining 87
               unrelated sections together this way made the whole
               document's reported height collapse to its single
               tallest link -- <space> paging then thought the first
               screenful was the entire message. A genuinely trivial
               single-cell wrapper (this guard's true case) has
               nothing of its own to lose by inlining; a single ROW
               that's itself a real multi-cell split does, and now
               falls through below to the ordinary path instead,
               which re-walks it via htmlatk_Render/RenderTableAsLset
               and gets its own row-view(s) in the flow like any other
               table. */
            struct lset *inner;
            dataobject_Destroy((struct dataobject *) leaf);
            SpliceSoleTable(st, &innerRows, td, tr, tableNode, soleTable);
            inner = innerRows.items[0];
            lsetvec_free(&innerRows);
            return inner;
        }
        /* More than one row, or a single row that's itself a real
           split (see the left==NULL guard above), or the attempt
           failed outright -- no single leaf to attach directly; undo
           any failure flag from this abandoned attempt (BuildLsetGrid
           only sets it on a genuine "no rows at all" case) and fall
           through to the general path below, which re-walks and
           rebuilds this same <table> the ordinary way via
           htmlatk_Render's own tag dispatch. */
        lsetvec_free(&innerRows);
        st->hardfail = savedHardfail;
    }

    ct = (struct text *) class_NewObject("text");
    if (ct) {
        /* A bare text object with no global style lays out fully
           justified (text.c's InitStateVector default,
           style_LeftAndRightJustified); the message body avoids that
           only through text822.c's own left-justified GlobalStyle.
           Give each cell the same default -- browsers left-align --
           which align=/text-align marks inside the cell still
           override (roadmap.md item 10, 2026-09-27). */
        struct style *leftSt = JustificationStyleFor(style_LeftJustified);
        if (leftSt) text_SetGlobalStyle(ct, leftSt);
        if (!CellIsEmpty(td)) {
            long celllen = 0;
            SetNextRenderContext(st, hasBg ? bgbuf : NULL, 1);
            if (!htmlatk_RenderAmbient(ct, 0, td->children, tableNode, tr, td, st->resolver, st->resolverRock, &celllen, TRUE))
                st->hardfail = 1;
        }
        /* A fresh "text" object defaults to editable
           (simpletext__InitializeObject sets pendingReadOnly = FALSE,
           smpltext.c) -- only the top-level message body ever gets
           marked read-only (messwind.c/captions.c, when t822view_New()
           builds it), never a nested cell's own text object. Found
           live 2026-09-15: this silently defeated
           htmlatk_HandleLinkHit()'s read-only gate for every
           cell-based link (its "don't launch a browser out from under
           an in-progress edit" check has no ESC-~ equivalent for a
           cell, and without this call was simply always false) --
           clicks placed the caret exactly like plain text, but never
           reached the launch/copy action. */
        text_SetReadOnly(ct, TRUE);
        leaf->dobj = (struct dataobject *) ct;
        /* "htmllinkview" (htmllinkv.ch/.c), not the auto-derived
           plain "textview" (dataobject_ViewName()'s default for a
           bare "text" object) -- so a click on link text inside this
           cell reaches htmlatk_HandleLinkHit() the same way a click
           in the top-level message body does (t822view__Hit,
           text822v.c). Found live 2026-09-14: National Grid's one
           plain-text link ("National Grid" in the header) sits four
           <table>s deep in exactly this kind of cell, and was
           unreachable by t822view's own Hit() override alone. */
        strcpy(leaf->viewname, "htmllinkview");
        strcpy(leaf->dataname, "text");
        leaf->minwidth = TextMaxEmbeddedLsetMinwidth(ct);
    } else {
        /* class_NewObject("text") failed -- a real ATK object-
           allocation failure (htmlatk.h's Returns-FALSE contract);
           leave this one leaf blank (degrade, not crash) rather than
           aborting the whole table over one cell. */
        st->hardfail = 1;
    }
    /* ApplyBgColorRecursive, not a plain field assignment: leaf's own
       ct (just built above, general path) may itself embed a further
       nested lset view -- e.g. a floated image beside flowing text --
       which a bare leaf->bgcolor write would never reach. See its
       comment. */
    if (hasBg) ApplyBgColorRecursive(leaf, bgbuf);
    leaf->valign = CellValign(td, tr);
    RaiseMinHeight(leaf, NodeMinHeight(td));
    leaf->padding = TableCellPadding(tableNode);
    {
        long pad[4];
        CellCssPadding(td, pad);
        leaf->padtop = pad[0]; leaf->padright = pad[1];
        leaf->padbottom = pad[2]; leaf->padleft = pad[3];
        /* As in SpliceSoleTable: the minimum covers the padding. */
        if (leaf->minwidth > 0) leaf->minwidth += 2 * leaf->padding + pad[1] + pad[3];
    }
    if (RoundLeaf(leaf, td)) return leaf;
    return StackBorders(st, leaf, td);
}

/* Fills a fresh root lset tree from tablenode's row/cell structure:
   one lset per real row, each row an lsetview_MakeHorz chain of that
   row's own cells (colspan cells get a proportionally larger weight
   in that chain -- see ComputeTableGrid/LsetChainPctWeighted above).
   Reuses CollectRows for row collection; cells within a row are the
   row node's own direct <td>/<th> children only -- HTML rows never
   nest their cells inside a transparent wrapper the way
   <tbody>/<thead> wrap rows.

   Rows are NOT stacked via a second lset/lpair layer (an earlier
   version of this function did that and it was wrong -- see
   htmlatk.h's judgment-call log for the full root-cause writeup:
   lpair__DesiredSize's row-stacking branch, src/atk/supportviews/
   lpair.c:354-364, never sums its children's real heights, only
   echoes/caps whatever height it was given, which is fine for lset's
   original fixed-window-pane use case but wrong for a content-driven
   inset in flowing text). Instead RenderTableAsLset below inserts
   each row as its own view directly into the surrounding text's own
   line flow -- the same per-line auto-height stacking this renderer
   already uses for every other block. A row with zero real cells
   (e.g. a stray bare <tr></tr>) is dropped from the result entirely
   rather than inserted as a placeholder. Returns FALSE (leaving
   *outRows empty) only if the table has no real rows anywhere. */
/* A row counts as "blank" for coalescing purposes if it has at least
   one real <td>/<th> cell and every one of them is CellIsEmpty -- a
   row with NO real cells at all isn't "blank content" in the same
   sense, it's just dropped by the main build loop below regardless
   (cells.count==0 never gets pushed to outRows), so it doesn't need
   coalescing logic of its own. */
static int RowIsEntirelyBlank(const struct htmlnode *tr)
{
    const struct htmlnode *td;
    int any = 0;
    for (td = tr->children; td; td = td->next) {
        if (!htmlpart_IsElement(td)) continue;
        if (!NodeIsCell(td)) continue;
        any = 1;
        if (!CellIsEmpty(td)) return 0;
    }
    return any;
}

/* The pixel height a blank row asks for, its own or its tallest
   cell's (NodeMinHeight), 0 for none. */
static int RowSpacerHeight(const struct htmlnode *tr)
{
    const struct htmlnode *td;
    int h = NodeMinHeight(tr), c;
    for (td = tr->children; td; td = td->next)
        if (NodeIsCell(td) && (c = NodeMinHeight(td)) > h) h = c;
    return h;
}

/* Real marketing/newsletter HTML routinely uses all-<td>-empty spacer
   <tr>s purely for vertical padding -- sometimes stacked (several
   consecutive blank rows), sometimes one isolated blank row between
   every real content row (both confirmed live in the National Grid
   fixture: a run of blanks between two footer blocks, AND -- found
   later the same day via wdc's own mouseover boundary-hunting in the
   rendered ez view, then confirmed structurally via `htmlatktest.test
   roundtrip` showing LSET-AT[9]/[13]/[17]/... as genuinely empty
   CELL-TEXT-CONTENT len=0 -- a single blank <tr> alternating with
   every one of the ~9 real content rows in the fixture's main body).
   Every blank row without a declared height is dropped, isolated or
   not (one with a pixel height is kept at exactly that height,
   RowSpacerHeight, since 2026-11-16): built as an ordinary row, each
   one becomes its own full text-line-height view in the surrounding
   flow per RenderTableAsLset below (a row of cells can't be shorter
   than a text line -- an 8px spacer and a full blank text line both
   come out the same size that way),
   so keeping even one isolated blank row between every real row means
   doubling the row count and, empirically, most of the "too much
   whitespace" complaint. An earlier version of this function only
   coalesced runs of 2+ consecutive blanks down to one, on the theory
   that an isolated blank row was "ordinary, real, intentional
   spacing" worth preserving -- that theory doesn't survive contact
   with a template that alternates content/spacer on every row. */
/* Reserves grid columns [c, end) of row r that are held by rowspan
   cells from earlier rows, stopping at the first free column; with
   toEnd, fills free gaps too (proportional filler) and runs to the end.
   Each run owned by one spanning cell becomes a single empty leaf,
   pixel-fixed when that cell is, colored like it. Returns the new c. */
static long PushRowspanPlaceholders(const struct tablegrid *g, long r, long c, int toEnd,
                                    const struct htmlnode *tablenode, struct hax_state *st,
                                    struct wlvec *cells, long *rowWeight)
{
    while (c < g->ncols) {
        const struct gridslot *slot = &g->occ[r * g->stride + c];
        long start = c, fixedpx = 0;
        struct lset *leaf;
        char bgbuf[32];
        if (slot->td && GridIsSide(g, slot->td)) {
            while (c < g->ncols && g->occ[r * g->stride + c].td == slot->td) ++c;
            continue;	/* built beside the rows instead (FindSideColumns) */
        }
        if (slot->td) {
            while (c < g->ncols && g->occ[r * g->stride + c].td == slot->td) ++c;
            fixedpx = CellFixedPixelWidth(slot->td, tablenode);
            if (fixedpx == 0 && c - start == 1 && g->collapsible[start]) fixedpx = 1;
        } else if (toEnd) {
            while (c < g->ncols && !g->occ[r * g->stride + c].td) ++c;
        } else {
            break;
        }
        leaf = MakeFillerLeaf(st);
        if (!leaf) continue;
        if (slot->td && CellBgColorX11Cascaded(slot->td, slot->tr, tablenode, bgbuf, sizeof(bgbuf)))
            ApplyBgColorRecursive(leaf, bgbuf);
        wlvec_push(cells, leaf, c - start, fixedpx);
        if (slot->td && cells->count > 0 && c - start == CellColspan(slot->td))
            cells->items[cells->count - 1].px = CellDeclaredPixelWidth(slot->td);
        *rowWeight += c - start;
    }
    return c;
}

static int BuildLsetGrid(const struct htmlnode *tablenode, struct hax_state *st, struct lsetvec *outRows)
{
    struct nodevec rows;
    struct tablegrid grid;
    long r, ncols;
    long *rowStart;

    lsetvec_init(outRows);
    CollectRows(tablenode, &rows);
    ComputeTableGrid(&rows, &grid);
    ComputeColumnFixed(&grid, &rows, tablenode);
    FindSideColumns(&grid, &rows);
    ncols = grid.ncols - grid.sidecols;
    /* outRows index where each source row's output begins, for the
       RowFirstPlacement reordering after the loop. */
    rowStart = (long *) malloc((rows.count + 1) * sizeof(long));

    for (r = 0; r < rows.count; ++r) {
        const struct htmlnode *tr = rows.items[r];
        const struct htmlnode *td;
        struct wlvec cells;
        struct lset *rowRoot;
        long rowWeight = 0;

        if (rowStart) rowStart[r] = outRows->count;

        /* Blank-row dropping has to run BEFORE the sole-nested-table
           splice check below, not after -- NodeIsVisuallyEmpty now
           looks inside a nested <table> to judge real blankness (see
           its own comment), so RowIsEntirelyBlank correctly recognizes
           a <tr> whose sole cell wraps nothing but a blank spacer
           table. Checking splice-eligibility first (an earlier version
           of this code did) meant a genuinely blank spacer-table row
           always got recursed into and spliced in as its own row
           regardless. Every blank row is dropped, not just runs of 2+
           (see RowIsEntirelyBlank's own comment on why isolated blanks
           turned out not to be safe to keep) -- UNLESS dropping it
           would fuse two sections together with no visible seam
           between them where a real browser shows one: either (a) the
           two neighboring rows resolve to different colors (or
           colored/colorless), or (b) either neighbor is its own
           independently bordered box, even if it happens to share its
           neighbor's exact color (found live 2026-09-25/26,
           bookrack.html, two bugs in the same feature: first, a blank
           spacer between an olive "FEATURED TITLES" banner and its
           own light-blue content section was rendering as a seamless
           patch of blue instead of Thunderbird's white gap -- the
           spacer wasn't miscolored, it was just gone, so the two
           differently-colored rows became directly adjacent; second,
           once that was fixed, wdc's own follow-up screenshot showed
           two SAME-colored book-review cards -- each its own `style=
           "border-bottom: ...px solid ...;" bgcolor="#E2EFF0"` box --
           still fusing into one seamless block with no visible divider,
           because same-color rows were still being dropped
           unconditionally; matching colors don't make two independently
           bordered boxes into one continuous painted region). Only the
           FIRST row of a run is checked (a run's later rows always see
           their immediate predecessor as blank and drop unconditionally,
           which naturally coalesces the run down to at most one kept
           spacer, same as the old runs-of-2+ behavior); the checks look
           at the source <tr> nodes directly (RowEffectiveBgColor,
           RowHasVisibleBorder), not at anything already built, so they
           work the same whether the neighboring row is an ordinary cell
           row or itself a sole-nested-table splice below. */
        if (RowIsEntirelyBlank(tr)) {
            int keepAsSpacer = 0, sh = RowSpacerHeight(tr);
            /* A blank row with a pixel height is a spacer of exactly
               that height, now that a row can be one (a fixed-height
               filler, as table padding and <hr> margins use): the
               drop below predates that. LinkedIn's 16px spacers
               between its posts (2026-11-16). */
            if (sh > 0) {
                struct lset *sp = MakeFillerLeaf(st);
                char bgbuf[32];
                if (sp) {
                    sp->fixedheight = sh;
                    if (RowEffectiveBgColor(tr, tablenode, bgbuf, sizeof(bgbuf))) {
                        strncpy(sp->bgcolor, bgbuf, sizeof(sp->bgcolor) - 1);
                        sp->bgcolor[sizeof(sp->bgcolor) - 1] = '\0';
                    }
                    lsetvec_push(outRows, sp);
                }
                continue;
            }
            {
                char rc[32];
                long rpx = RowRuleBorder(tr, rc, sizeof(rc));
                struct lset *sp;
                if (rpx > 0 && (sp = MakeFillerLeaf(st)) != NULL) {
                    sp->fixedheight = rpx;
                    strncpy(sp->bgcolor, rc, sizeof(sp->bgcolor) - 1);
                    sp->bgcolor[sizeof(sp->bgcolor) - 1] = '\0';
                    lsetvec_push(outRows, sp);
                    continue;
                }
            }
            if (r == 0 || !RowIsEntirelyBlank(rows.items[r - 1])) {
                char prevBuf[32], nextBuf[32];
                int prevHas = (r > 0) &&
                    RowEffectiveBgColor(rows.items[r - 1], tablenode, prevBuf, sizeof(prevBuf));
                long runEnd = r;
                int nextHas;
                while (runEnd < rows.count && RowIsEntirelyBlank(rows.items[runEnd]))
                    ++runEnd;
                nextHas = (runEnd < rows.count) &&
                    RowEffectiveBgColor(rows.items[runEnd], tablenode, nextBuf, sizeof(nextBuf));
                if (prevHas != nextHas || (prevHas && nextHas && strcmp(prevBuf, nextBuf) != 0))
                    keepAsSpacer = 1;
                else if ((r > 0 && RowHasVisibleBorder(rows.items[r - 1])) ||
                         (runEnd < rows.count && RowHasVisibleBorder(rows.items[runEnd])))
                    keepAsSpacer = 1;
            }
            if (!keepAsSpacer) continue;
            /* else fall through: build this one row the ordinary way
               below -- it's still genuinely colorless itself
               (RowIsEntirelyBlank guarantees no real content, and this
               table/row/cell's own cascade is checked fresh by
               BuildLsetCell same as any other cell), so it renders as
               a plain blank line, giving the color boundary a real
               visible gap instead of a false seam. */
        }

        {
            /* A row with exactly one real cell whose sole content is
               itself a <table> gets that inner table's OWN rows
               spliced in directly, each already independently
               built+padded to THAT inner table's own column count --
               not this (outer) table's ncols. Splicing raw <tr> nodes
               and padding them all against one shared ncols (an
               earlier version of this fix, 2026-08-16) was wrong: it
               smeared together column counts for what are semantically
               separate, unrelated table layouts. Confirmed live,
               National Grid, 2026-08-16 (wdc's own screenshot): a
               genuine 2-column footer row (logo + social icons)
               elsewhere in the SAME outer wrapper pushed the whole
               table's ncols to 2, so every other, genuinely
               single-column spliced-in row got padded with a spurious
               empty 50% filler -- visually squishing real
               single-column content into the left half of the window.
               Recursing here (BuildLsetGrid calling itself on
               soleTable) keeps each nested table's column alignment
               fully self-contained. */
            const struct htmlnode *soleCell = NULL;
            const struct htmlnode *soleTable;
            int soleCellSeen = 0;
            for (td = tr->children; td; td = td->next) {
                if (!htmlpart_IsElement(td)) continue;
                if (!NodeIsCell(td)) continue;
                if (GridIsSide(&grid, td)) continue;
                if (soleCellSeen) { soleCell = NULL; break; } /* more than one real cell */
                soleCell = td;
                soleCellSeen = 1;
            }
            if (soleCell && NodeIsSoleNestedTable(soleCell, &soleTable)) {
                struct lsetvec innerRows;
                long j;
                char bgbuf[32];
                int hasBg = CellBgColorX11Cascaded(soleCell, tr, tablenode, bgbuf, sizeof(bgbuf));
                int pushed = PushCellAmbient(st, hasBg, bgbuf);
                int built = BuildLsetGrid(soleTable, st, &innerRows);
                if (pushed) --st->ambientDepth;
                if (built) {
                    SpliceSoleTable(st, &innerRows, soleCell, tr, tablenode, soleTable);
                    for (j = 0; j < innerRows.count; ++j)
                        lsetvec_push(outRows, innerRows.items[j]);
                }
                lsetvec_free(&innerRows);
                continue;
            }
        }

        wlvec_init(&cells);
        {
            long col = 0, realCells = 0;
            for (td = tr->children; td; td = td->next) {
                struct lset *leaf;
                long weight, fixedpx;
                if (!NodeIsCell(td)) continue;
                if (grid.occ) col = PushRowspanPlaceholders(&grid, r, col, 0, tablenode, st, &cells, &rowWeight);
                if (GridIsSide(&grid, td)) { col += CellColspan(td); continue; }
                leaf = BuildLsetCell(td, tr, tablenode, st, &weight, &fixedpx);
                /* An empty cell takes its column's width (ComputeColumnFixed). */
                if (grid.colfixed && weight == 1 && fixedpx == 0 && col < grid.ncols
                    && grid.colfixed[col] > 0 && NodeIsVisuallyEmpty(td))
                    fixedpx = grid.colfixed[col];
                if (grid.occ && weight == 1 && fixedpx == 0 && col < grid.ncols && grid.collapsible[col])
                    fixedpx = 1;
                if (leaf) {
                    wlvec_push(&cells, leaf, weight, fixedpx);
                    /* A cell of images alone, with no declared width,
                       weighs its images' natural width, as a browser
                       sizes it: Kohl's hero is three such slices in a
                       row, which an even split rescaled differently. */
                    if (cells.count > 0) {
                        long px = CellDeclaredPixelWidth(td);
                        if (px <= 0 && (px = LsetFixedContentWidth(leaf)) < 0) px = 0;
                        cells.items[cells.count - 1].px = px;
                    }
                    rowWeight += weight; ++realCells;
                }
                col += weight;
            }
            if (realCells == 0) {	/* only placeholders: drop the row, as before */
                long k;
                for (k = 0; k < cells.count; ++k) dataobject_Destroy((struct dataobject *) cells.items[k].leaf);
                cells.count = 0;
            }
            else if (grid.occ) PushRowspanPlaceholders(&grid, r, col, 1, tablenode, st, &cells, &rowWeight);
        }
        if (cells.count > 0) {
            /* Pad out to the table's shared column count so this
               row's cells stay aligned with sibling rows that have a
               different local cell count (see ComputeTableGrid's own
               comment) -- e.g. a colspan-free data row under a
               colspan header, or a genuinely ragged row. Filler is
               always proportional (fixedpx=0) -- it exists purely for
               colspan cross-row alignment, unrelated to any real
               cell's fixed-pixel sizing. */
            if (rowWeight < ncols) {
                struct lset *filler = MakeFillerLeaf(st);
                if (filler) wlvec_push(&cells, filler, ncols - rowWeight, 0);
            }
            rowRoot = BuildLsetChain(cells.items, cells.count, lsetview_MakeHorz, lsetview_MakeHorzFixed, st);
            if (rowRoot) lsetvec_push(outRows, rowRoot);
        }
        wlvec_free(&cells);
    }
    if (rowStart) {
        rowStart[rows.count] = outRows->count;
        for (r = 1; r < rows.count; ++r) {
            long a = rowStart[r - 1], b = rowStart[r], e = rowStart[r + 1], k;
            struct lset **tmp;
            if (!RowFirstPlacement(&grid, &rows, r) || a == b || b == e) continue;
            tmp = (struct lset **) malloc((e - a) * sizeof(*tmp));
            if (!tmp) continue;
            for (k = b; k < e; ++k) tmp[k - b] = outRows->items[k];
            for (k = a; k < b; ++k) tmp[(e - b) + (k - a)] = outRows->items[k];
            for (k = a; k < e; ++k) outRows->items[k] = tmp[k - a];
            free(tmp);
        }
        free(rowStart);
    }
    if (grid.nside > 0) {
        /* Side columns (FindSideColumns): [left side cells | the other
           rows, stacked | right side cells], one row in all. */
        struct wlvec cells, stack;
        struct lset *middle = NULL, *row;
        long k;
        int i;
        wlvec_init(&stack);
        for (k = 0; k < outRows->count; ++k) wlvec_push(&stack, outRows->items[k], 1, 0);
        if (stack.count > 0) middle = BuildLsetBalancedVertStack(stack.items, 0, stack.count, st);
        if (!middle) middle = MakeFillerLeaf(st);
        wlvec_free(&stack);
        wlvec_init(&cells);
        for (i = 0; i < grid.nside; ++i) {
            long weight, fixedpx;
            struct lset *leaf;
            if (i == grid.nleft && middle) wlvec_push(&cells, middle, ncols > 0 ? ncols : 1, 0);
            leaf = BuildLsetCell(grid.side[i], rows.items[0], tablenode, st, &weight, &fixedpx);
            if (leaf) wlvec_push(&cells, leaf, weight, fixedpx);
        }
        if (grid.nleft == grid.nside && middle) wlvec_push(&cells, middle, ncols > 0 ? ncols : 1, 0);
        row = (cells.count > 0) ? BuildLsetChain(cells.items, cells.count, lsetview_MakeHorz, lsetview_MakeHorzFixed, st) : NULL;
        wlvec_free(&cells);
        if (row) {
            outRows->count = 0;
            lsetvec_push(outRows, row);
        }
    }
    nodevec_free(&rows);
    FreeTableGrid(&grid);

    if (outRows->count == 0) {
        /* A structurally empty/malformed table (no real rows anywhere)
           is not a FAILURE -- there's simply nothing to render, the
           same graceful degrade the old table/spread path had (grow
           to a minimal empty grid, still return TRUE). Does NOT set
           st->hardfail: this branch fires often now that there's no
           more fallback path to catch it first -- both genuinely
           empty <table>s in real mail (decorative/spacer markup) and
           discarded "peek" attempts from BuildLsetCell's sole-nested-
           table shortcut (a real, common, harmless case for a nested
           table that isn't a single row) hit this every time. Marking
           the whole render failed for either would be wildly
           disproportionate -- RenderHtmlPart falls back the ENTIRE
           message to plain text on a hardfail (see text822.c), and
           this needs to stay reserved for genuine construction
           failures (allocation failures, which still propagate via
           their own explicit st->hardfail=1 sites elsewhere in this
           file), not "this one table/peek had nothing in it." */
        return FALSE;
    }
    /* "Tableau" detection and row-combining: a table whose own <table
       width=NNN> attribute declares a real pixel design width, or that
       has -- anywhere among its own rows, including whatever nested
       tableau tables got spliced/inlined into them above -- a nonzero
       composed minwidth already, gets ALL its rows folded into one
       MakeVert-stacked lset subtree (reusing BuildLsetChain, the same
       row-stacking mechanism BuildLsetLeafFromFloatTable below already
       uses) instead of being returned as N independently-embedded row
       views. This is what lets Step 2 (the scrollable tableau wrapper
       view, htmlatk.h/html-scroll-plan.md) treat the whole table as ONE
       scrollable unit with every row staying column-aligned as the user
       scrolls, rather than one independent (and un-synchronized)
       scrollbar per row -- confirmed live 2026-09-20 that a plain
       per-row approach would hit this for real: national-grid.html's
       own width="750" table has 16 direct rows, only one of which
       (the gas-meter icon row) is genuinely wide. A plain percentage-
       only table (every row's composed minwidth is 0, no width=
       attribute of its own) is untouched, returned exactly as built
       above -- today's per-row embedding, unchanged. */
    {
        long tableWidth = ParseFixedPixelWidth(htmlpart_GetAttr(tablenode, "width"));
        long floor = tableWidth;
        long r2;
        for (r2 = 0; r2 < outRows->count; ++r2)
            if (outRows->items[r2]->minwidth > floor) floor = outRows->items[r2]->minwidth;
        if (floor > 0) {
            if (outRows->count == 1) {
                outRows->items[0]->minwidth = floor;
            } else {
                struct wlvec rowCells;
                struct lset *combined;
                long r3;
                wlvec_init(&rowCells);
                for (r3 = 0; r3 < outRows->count; ++r3)
                    wlvec_push(&rowCells, outRows->items[r3], 1, 0);
                combined = BuildLsetBalancedVertStack(rowCells.items, 0, rowCells.count, st);
                wlvec_free(&rowCells);
                if (combined) {
                    if (floor > combined->minwidth) combined->minwidth = floor;
                    outRows->count = 0; /* original row pointers now live on as combined's own left/right subtree, not discarded */
                    lsetvec_push(outRows, combined);
                }
                /* combined == NULL: allocation failure, st->hardfail
                   already set by BuildLsetChain -- fall through leaving
                   outRows as the original uncombined rows, same
                   degrade-not-crash posture as this file's other OOM
                   paths. */
            }
        }
    }
    return TRUE;
}

/* ==================================================================== *
 * Floated adjacent tables (align="left"/align="right"). Real marketing
 * HTML routinely lays two things side by side -- an icon and a
 * paragraph of text, say -- not with a single <tr> holding two <td>s
 * (the case BuildLsetGrid/BuildLsetChain above already handle) but
 * with two SIBLING <table>s, one align="left" and the next
 * align="right", relying on the browser's float layout to place them
 * beside each other. Confirmed live, National Grid's gas-meter row:
 * a width="10%" align="left" table holding just the icon, immediately
 * followed by a width="85%" align="right" table holding the
 * paragraph (revival/tests/national-grid.html, ~line 279-297).
 *
 * Both of those tables are individually a single row/single cell --
 * i.e. exactly what TableIsTrivialWrapper (above) treats as pure
 * structural boilerplate and unwraps into plain flowing content. That
 * unwrapping is exactly what breaks this idiom: once unwrapped, the
 * icon and paragraph both end up as ordinary inline content of the
 * SAME surrounding textview (confirmed via htmlatktest.test dump,
 * 2026-08-19: LSET-AT[21] came out as one single textview leaf, image
 * view character followed directly by the paragraph's text runs, no
 * lset split at all) -- and textview has no CSS-style "float" layout
 * of its own to place wrapped-around text beside a tall inline view;
 * every line after the image's own line starts back at the column's
 * full left edge, below the image, not beside it. The fix has to
 * happen a level up: an align="left"/"right" table must NOT be
 * silently unwrapped, so its content survives as a distinct unit that
 * TryPairFloatedTables (below) can combine with its sibling into a
 * genuine 2-column lset split -- a real fixed left/right partition,
 * where the text side's OWN (narrower) textview then wraps its
 * paragraph within that partition on every line, not just the first.
 * ==================================================================== */

/* Returns "left"/"right" (unowned -- a literal, not a copy) if
   tablenode declares align="left" or align="right", else NULL.
   align="center" -- the default alignment used constantly throughout
   this fixture corpus for genuinely-centered layout wrapper tables --
   is deliberately NOT treated as a float signal, only left/right are;
   nor is any other tag, since this floated-table-pair idiom is the
   one real shape found in the corpus (see this section's header
   comment) -- a bare align="left" on some other block-level tag isn't
   handled here. */
static const char *TableFloatAlign(const struct htmlnode *tablenode)
{
    const char *a;
    if (strcmp(tablenode->tag, "table") != 0) return NULL;
    a = htmlpart_GetAttr(tablenode, "align");
    if (!a) return NULL;
    if (strcmp(a, "left") == 0) return "left";
    if (strcmp(a, "right") == 0) return "right";
    return NULL;
}

/* Unlike ParseFixedPixelWidth above, a floated table's own width="N%"
   is directly usable here despite that function's "no container width
   available" problem -- resolving one standalone into absolute pixels
   would need a container width, but weighing it against a SIBLING
   floated table's own declared percentage doesn't: the pair's two
   declared percentages (e.g. 10%/85% for National Grid's icon+text
   row) already express the ratio TryPairFloatedTables needs, directly
   usable as BuildLsetChain leaf weights, with no absolute container
   width involved at all. Returns 0 (not a usable weight) for anything
   that isn't a bare positive integer followed by '%'. */
static long ParsePercentForFloatWeight(const char *s)
{
    long v;
    char *end;
    if (!s || !*s) return 0;
    v = strtol(s, &end, 10);
    if (end == s || v <= 0) return 0;
    if (strcmp(end, "%") != 0) return 0;
    if (v > 100) v = 100;
    return v;
}

/* The pixel width a built lset subtree genuinely needs when its only
   content is loaded images and fixed-width spacers, -1 if it holds
   real text or anything else whose width isn't fixed. Measured from
   the loaded image objects, so it works where the HTML gives no
   width= -- bookrack.html's Featured Titles covers declare only
   height="200". */
static long LsetFixedContentWidth(struct lset *ls);

static long TextFixedContentWidth(struct text *t)
{
    long i, tlen, best = 0;
    if (!t) return 0;
    tlen = text_GetLength(t);
    for (i = 0; i < tlen; ++i) {
        struct environment *env = environment_GetInnerMost(t->rootEnvironment, i);
        if (env && env->type == environment_View && env->data.viewref) {
            struct dataobject *dob = env->data.viewref->dataObject;
            long w;
            if (!dob) continue;
            if (class_IsTypeByName(class_GetTypeName(dob), "image"))
                w = image_Width((struct image *) dob);
            else if (strcmp(class_GetTypeName(dob), "lset") == 0)
                w = LsetFixedContentWidth((struct lset *) dob);
            else return -1;
            if (w < 0) return -1;
            if (w > best) best = w;
        } else if (!is_collapsible_space((unsigned char) text_GetChar(t, i))) {
            return -1;
        }
    }
    return best;
}

static long LsetFixedContentWidth(struct lset *ls)
{
    long l, r;
    if (!ls) return 0;
    if (!ls->left && !ls->right) {
        long w;
        if (!ls->dobj) return 0;
        if (strcmp(class_GetTypeName(ls->dobj), "text") == 0)
            w = TextFixedContentWidth((struct text *) ls->dobj);
        else if (strcmp(class_GetTypeName(ls->dobj), "lset") == 0)
            w = LsetFixedContentWidth((struct lset *) ls->dobj);
        else return -1;
        /* The leaf's padding is inside its width: bookrack's header
           icons (cellpadding 2) lost 4px to it (2026-11-15). */
        if (w > 0) w += 2 * ls->padding + ls->padleft + ls->padright;
        return w;
    }
    l = LsetFixedContentWidth((struct lset *) ls->left);
    r = LsetFixedContentWidth((struct lset *) ls->right);
    if (ls->type == lsetview_MakeHorzFixed) l = ls->pct;
    else if (ls->type == lsetview_MakeHorzFixedRight) r = ls->pct;
    if (l < 0 || r < 0) return -1;
    if (ls->type == lsetview_MakeVert || ls->type == lsetview_MakeVertFixed)
        return (l > r) ? l : r;
    return l + r;
}

/* Returns the declared pixel width of the sole <img> in n's subtree if
   n's only real content (ignoring whitespace-only text and pass-
   through wrapper tags like <a>/<center>/<font>/<td>/<tr>) is exactly
   that one image, else 0. Used below to give a floated table's icon
   column a FIXED pixel width instead of a percentage share of the
   container -- unlike a percentage split, a fixed split doesn't shrink
   the icon as the window narrows (lpair_ComputeSizesFromTotal carves
   fixed pixels off first, the same mechanism CellFixedPixelWidth above
   already uses for spacer cells), matching real-browser behavior where
   a fixed-size icon stays put and the flexible text column is what
   gives way first. Found live, 2026-08-19, right after the divider-bar
   fix shipped: without this, National Grid's gas-meter icon visibly
   got clipped/chopped in a narrow window because its percentage-split
   column shrank right along with the row, while its bitmap doesn't
   scale down to fit a smaller view -- the same row's OTHER (top,
   non-lset) image just overflows off-screen uncropped instead, which
   is what made the inconsistency obvious.

   Returns 0 (not -1) for "nothing found yet" so the recursion can walk
   an empty subtree; -1 means "disqualified" (real text present, more
   than one image, or an image with no usable pixel width) and is
   never itself returned to a caller outside this function -- see its
   only call site below, which treats non-positive as "don't use a
   fixed width here." */
static long FloatTableSoleImageWidth(const struct htmlnode *n)
{
    const struct htmlnode *c;
    long found = 0;

    if (htmlpart_IsText(n)) {
        long i;
        for (i = 0; i < n->textlen; ++i) {
            if (!is_collapsible_space((unsigned char) n->text[i])) return -1;
        }
        return 0;
    }
    if (strcmp(n->tag, "img") == 0) {
        long w = ParseFixedPixelWidth(htmlpart_GetAttr(n, "width"));
        return (w > 0) ? w : -1;
    }
    for (c = n->children; c; c = c->next) {
        long w = FloatTableSoleImageWidth(c);
        if (w < 0) return -1;
        if (w > 0) {
            if (found > 0) return -1; /* more than one image -- not "just an icon" */
            found = w;
        }
    }
    return found;
}

/* Builds a single lset leaf/subtree for one side of a floated-table
   pair. tablenode is itself always a <table> here (TryPairFloatedTables
   below only ever calls this on the two floated tables directly, never
   on a <td>), so BuildLsetGrid -- the same builder RenderTableAsLset
   uses for an ordinary table -- is the right tool, not BuildLsetCell
   (which expects a <td>).

   A real floated table's content side is very often MORE than one row
   -- a title row, a synopsis paragraph, a Buy-button row are three
   separate <tr>s in the Book Rack fixture's book-card idiom -- and
   this leaf has to come back as exactly one lset for TryPairFloatedTables
   to pair against its sibling column, so multiple rows get stacked
   here via BuildLsetChain(lsetview_MakeVert), the same chain-builder
   BuildLsetGrid itself uses for a row's cells (lsetview_MakeHorz)
   just turned the other axis. This used to instead keep only
   rows.items[0] and dataobject_Destroy() every row after it -- found
   live 2026-08-20 against Book Rack, wdc reported synopsis text and
   Buy-button links vanishing outright for several entries; every one
   of those was exactly this: real row content silently destroyed
   here. Each row is sized to its own real desired height, not an
   equal/weighted share of the stack -- see lpair_AUTOHEIGHT
   (lpair.ch/lpair.c), set unconditionally on every node BuildLsetChain
   builds. An empty/degenerate table (BuildLsetGrid finds no real rows
   at all) is not a failure, same as elsewhere in this file -- it
   becomes a blank filler leaf instead. */
static struct lset *BuildLsetLeafFromFloatTable(const struct htmlnode *tablenode, struct hax_state *st)
{
    struct lsetvec rows;
    struct lset *leaf;

    if (BuildLsetGrid(tablenode, st, &rows) && rows.count > 0) {
        struct wlvec cells;
        long i;

        wlvec_init(&cells);
        for (i = 0; i < rows.count; ++i) wlvec_push(&cells, rows.items[i], 1, 0);
        lsetvec_free(&rows);
        /* BuildLsetBalancedVertStack (see its own comment, above
           BuildLsetChain), not BuildLsetChain(...,MakeVert,...) --
           same deep-recursion reasoning applies here: a floated table
           with many rows would otherwise fold into a linear chain just
           like the one that crashed bookrack.html's main table. */
        leaf = (cells.count > 0) ? BuildLsetBalancedVertStack(cells.items, 0, cells.count, st) : NULL;
        wlvec_free(&cells);
        /* The floated table's own height="N" (bookrack's Featured
           Titles text column, height="200"); the stack's last row
           takes the slack (lpair_AUTOHEIGHT). */
        RaiseMinHeight(leaf, NodeMinHeight(tablenode));
        if (!leaf) return MakeFillerLeaf(st);
        /* Its own borders, as RenderTableAsLset gives any other table
           (missing here until the 2026-11-15 context review). A float
           is its own height, at the top, as in a browser: an empty
           filler below takes the pair's slack. Given to the last row
           instead, the slack grew a bordered float's bottom border into
           a solid bar, and vertically centered a one-cell float's text
           (a td's default valign) partway down the row. */
        {
            struct lset *box = TableBorders(st, TablePadRow(st, leaf, tablenode, 1, 1), tablenode);
            struct lset *fill, *node;
            fill = MakeFillerLeaf(st);
            node = (struct lset *) class_NewObject("lset");
            if (!fill || !node) return box;
            /* Wanting a blank text line's height, the filler made the
               row taller by that much. */
            fill->fixedheight = 1;
            node->nobar = node->noseam = node->autoheight = 1;
            node->type = lsetview_MakeVert;
            node->pct = 50;
            node->minwidth = box->minwidth;
            node->left = (struct dataobject *) box;
            node->right = (struct dataobject *) fill;
            return node;
        }
    }
    lsetvec_free(&rows);
    return MakeFillerLeaf(st);
}

/* Top-level entry: builds one lset per row (cells only, see
   BuildLsetGrid's note above for why rows are no longer stacked via a
   second lset/lpair layer) and inserts each as its own inline view at
   successive positions in the walker's text flow, one per line -- the
   same text_AlwaysAddView call this module uses for any single
   embedded view (lset does not override ViewName, falls through to
   the generic "lset"+"view"="lsetview" algorithm, Gate 1 section 1.6),
   just called once per row instead of once for the whole table.
   EnsureLineBreak between rows forces each row onto its own line the
   same way it does for any other line-level content in this file --
   without it, two back-to-back embedded views with no break between
   them could end up flowed onto the same line if they're narrow
   enough, which a row of an HTML table should never do. HTML
   width=/border= attributes are deliberately NOT consulted anywhere
   in this section -- lset has no border/gridline concept for a
   border= attribute to control, and per-column width hints have no
   real signal in the fixture corpus to act on (see htmlatk.h's
   judgment-call log); column proportions come entirely from
   colspan-derived weights (ComputeTableGrid/LsetChainPctWeighted
   above) instead. */
static int RenderTableAsLset(struct hax_state *st, const struct htmlnode *tablenode)
{
    struct lsetvec rows;
    long i, centerw, labelw = 0;
    int labelEst = 0;
    const char *tw = htmlpart_GetAttr(tablenode, "width");
    int ok = BuildLsetGrid(tablenode, st, &rows);
    /* !ok means BuildLsetGrid found no real rows -- a benign, common
       case (a genuinely empty/decorative <table>), not a failure; see
       BuildLsetGrid's own comment on why this must NOT set
       st->hardfail. Just render nothing for this table and move on. */
    if (!ok) { lsetvec_free(&rows); return FALSE; }
    FlushPendingSpace(st); /* AddView doesn't collapse into text runs like InsertLiteral does */
    /* A top-level <table width="512" align="center"> is a centered
       column, as a <div>'s max-width is (LinkedIn, 2026-11-14); its
       margins take the body color. Nested tables get the same from
       CenterFixedTable. */
    centerw = st->nested ? 0 : CenteredFixedTableWidth(tablenode);
    if (centerw > 0 && st->ambientDepth < HAX_AMBIENT_MAX) {
        struct hax_ambient *a = &st->ambient[st->ambientDepth++];
        a->bg[0] = '\0';
        a->maxwidth = centerw;
        a->halign = lset_HALIGN_CENTER;
        a->padleft = a->padright = 0;
        a->side = lset_HALIGN_NONE;
    } else
        centerw = 0;
    /* A shrink-to-fit table that is one short label, as
       CenterFixedTable sizes one standing alone in a cell: LinkedIn's
       outlined buttons, inside a link in a left-aligned cell. */
    if (centerw == 0 && (!tw || strcasecmp(tw, "auto") == 0))
        labelw = TableLabelWidth(tablenode, &labelEst);
    if (TableIsRound(tablenode)) JoinTableRows(st, &rows);
    for (i = 0; i < rows.count; ++i) {
        struct lset *rowRoot = rows.items[i];
        /* dataobject_ViewName (dataobj.c) always constructs "lsetview"
           generically from the class name -- it never looks at an lset
           instance's own ->viewname field (that field is a DIFFERENT,
           lset-specific mechanism, only ever consulted by lsetview's own
           makeview() for a LEAF's inner content, lsetv.c). So a tableau
           row (BuildLsetGrid's own combining step above, nonzero
           minwidth) has to be routed to the scrollable wrapper class
           explicitly, right here at the embedding call, rather than by
           setting rowRoot->viewname and expecting this lookup to honor
           it -- it wouldn't. */
        /* !st->nested: only the outermost table embedding gets its own
           scrollable wrapper -- see struct hax_state's own comment on
           `nested`. A table rendered via BuildLsetCell's cell-ambient
           recursion (st->nested == TRUE) keeps its plain view even when
           its own minwidth > 0; that minwidth already composed up into
           this cell's ancestor row (TextMaxEmbeddedLsetMinwidth), and
           wrapping it too produced a real, confirmed regression: a
           second, nested lsetscrollview inside the outer one, i.e. a
           table rendered with two independent horizontal scrollbars
           (Book Rack, 2026-09-25). */
        /* Every row, the first included: a table is a block, never on
           a line with the text before it (The Economist, 2026-09-28:
           a table after a link sat beside it, narrowed by it). */
        /* The table's CSS borders, exact to the pixel inside the row
           lsets: sides on every row, top and bottom on the first and
           last. */
        rowRoot = TablePadRow(st, rowRoot, tablenode, i == 0, i == rows.count - 1);
        {
            struct lset *round = RoundTable(st, rowRoot, tablenode);
            rowRoot = round ? round
                : StackTopBottom(st, StackSides(st, rowRoot, tablenode), tablenode,
                                 i == 0, i == rows.count - 1);
        }
        if (labelw > 0) {
            struct lset *placed = CenteredRowLeaf(rowRoot, labelw, st);
            if (placed != rowRoot) {
                placed->halign = ContentSide(st);
                placed->shrinkwidth = labelEst;	/* measured once it can be */
            }
            rowRoot = placed;
        }
        EnsureLineBreak(st);
        InsertRowView(st, rowRoot);
    }
    if (centerw > 0) --st->ambientDepth;
    lsetvec_free(&rows);
    st->spacePending = 0;
    return !st->hardfail;
}

/* ==================================================================== *
 * Main iterative walk (mirrors htmltext.c's structure -- see this
 * file's header comment).
 * ==================================================================== */

struct hax_walkitem { const struct htmlnode *node; int post; int marksOpened; };
struct hax_walkstack { struct hax_walkitem *items; long count, cap; };

static void ws_push(struct hax_walkstack *ws, const struct htmlnode *n, int post, int marksOpened)
{
    if (ws->count >= ws->cap) {
        long ncap = ws->cap ? ws->cap * 2 : 256;
        struct hax_walkitem *ni = (struct hax_walkitem *) realloc(ws->items, ncap * sizeof(struct hax_walkitem));
        if (!ni) return;
        ws->items = ni;
        ws->cap = ncap;
    }
    ws->items[ws->count].node = n;
    ws->items[ws->count].post = post;
    ws->items[ws->count].marksOpened = marksOpened;
    ++ws->count;
}

static void ws_push_siblings(struct hax_walkstack *ws, const struct htmlnode *first)
{
    struct nodevec tmp;
    long i;
    const struct htmlnode *s;

    nodevec_init(&tmp);
    for (s = first; s; s = s->next) nodevec_push(&tmp, s);
    for (i = tmp.count - 1; i >= 0; --i) ws_push(ws, tmp.items[i], 0, 0);
    nodevec_free(&tmp);
}

/* Called from the main dispatch immediately after popping a <table>
   n whose TableFloatAlign is non-NULL (see this file's floated-
   adjacent-tables section header comment above BuildLsetLeafFromFloatTable
   for the full idiom/root-cause writeup). Peeks at what the walk stack
   has queued up as n's very next unprocessed sibling -- ws.items[ws.count-1],
   guaranteed to be exactly that, and nothing else, because nothing
   else gets pushed onto ws between a sibling list's single batch push
   (ws_push_siblings, above) and this dispatch popping its items one at
   a time (the <table> case never itself pushes anything before
   reaching here) -- skipping over any whitespace-only text node in
   between (the routine gap left by source-formatting indentation
   between two sibling tags). If that next real sibling is itself a
   <table>, builds a genuine 2-column lset split from the pair (left/
   right slot chosen from n's OWN align, not the partner's, so a
   partner with no align of its own -- or even a contradicting one --
   still ends up correctly positioned relative to the side n explicitly
   requested; ordinary CSS float semantics work the same way, a floated
   element moves to its side and everything else just fills the rest),
   inserts it as a single embedded view exactly the way RenderTableAsLset
   inserts an ordinary row, consumes both n's already-popped entry (the
   caller's job) and the partner's still-queued one (this function's:
   done by simply shrinking ws.count, discarding the queued item
   without ever popping/dispatching it normally) from the stack, and
   returns TRUE. Returns FALSE (stack untouched, nothing inserted) if
   there's no real next sibling or it isn't a <table> -- the caller
   falls through to the ordinary single-column RenderTableAsLset path
   for n in that case, same as before this feature existed. */
#define FLOATRUN_MAX 8

static int TextIsAllSpace(const struct htmlnode *t)
{
    long i;
    for (i = 0; i < t->textlen; ++i)
        if (!is_collapsible_space((unsigned char) t->text[i])) return 0;
    return 1;
}

static int TryPairFloatedTables(struct hax_state *st, const struct htmlnode *n,
                                 const char *floatAlign, struct hax_walkstack *ws)
{
    long peek = ws->count - 1;
    const struct htmlnode *partner;
    const struct htmlnode *members[FLOATRUN_MAX];
    struct lset *leaves[FLOATRUN_MAX], *row;
    struct wleaf cells[FLOATRUN_MAX + 1] = {{0}};
    long weights[FLOATRUN_MAX], fixed[FLOATRUN_MAX];
    int sides[FLOATRUN_MAX];	/* 1 = floats right */
    long nm, nc, i, lastPeek, pctSum, nUnweighted;
    int nIsRight, allFixed, stoppedByClear;

    while (peek >= 0 && !ws->items[peek].post && htmlpart_IsText(ws->items[peek].node)) {
        const struct htmlnode *t = ws->items[peek].node;
        long i;
        int allWhitespace = 1;
        for (i = 0; i < t->textlen; ++i) {
            if (!is_collapsible_space((unsigned char) t->text[i])) { allWhitespace = 0; break; }
        }
        if (!allWhitespace) return FALSE;
        --peek;
    }
    if (peek < 0 || ws->items[peek].post) return FALSE;
    partner = ws->items[peek].node;
    if (!htmlpart_IsElement(partner) || strcmp(partner->tag, "table") != 0) return FALSE;

    /* The run: n, then every floated table directly after it (only
       whitespace between), stopping before one with CSS clear set,
       which starts a new line of floats in a browser. With no floated
       follower, the next table pairs with n as before, taking the side
       n leaves free. (Float runs added 2026-09-28; this was a 2-table
       pair only, with percentage widths only.) */
    members[0] = n; sides[0] = nIsRight = (strcmp(floatAlign, "right") == 0);
    nm = 1;
    lastPeek = peek;
    stoppedByClear = 0;
    for (;;) {
        const char *fa = TableFloatAlign(partner);
        char *clr;
        int cleared = 0;
        if (!fa) break;
        clr = htmlpart_GetStyleProp(partner, "clear");
        if (clr) { cleared = (strcasecmp(clr, "none") != 0); free(clr); }
        if (cleared) { stoppedByClear = 1; break; }
        members[nm] = partner; sides[nm] = (strcmp(fa, "right") == 0); ++nm;
        lastPeek = peek;
        if (nm >= FLOATRUN_MAX) break;
        --peek;
        while (peek >= 0 && !ws->items[peek].post && htmlpart_IsText(ws->items[peek].node)
               && TextIsAllSpace(ws->items[peek].node))
            --peek;
        if (peek < 0 || ws->items[peek].post) break;
        partner = ws->items[peek].node;
        if (!htmlpart_IsElement(partner) || strcmp(partner->tag, "table") != 0) break;
    }
    if (nm == 1 && stoppedByClear) return FALSE;	/* next float starts its own line */
    if (nm == 1) {	/* plain pair with the non-floated table found above */
        members[1] = ws->items[lastPeek].node; sides[1] = !nIsRight; nm = 2;
    }
    peek = lastPeek;

    /* Widths: a pixel width= is a fixed column; failing that, a lone
       icon or cover is fixed at its measured width (FloatTableSoleImageWidth,
       or LsetFixedContentWidth for a loaded image with no width=,
       bookrack.html's Featured Titles covers), even if the table also
       gives a percentage (National Grid's gas-meter icon); otherwise
       the member gets a proportional share, by its percentage width
       if it has one. */
    pctSum = 0; nUnweighted = 0; allFixed = 1;
    for (i = 0; i < nm; ++i) {
        long px = ParseFixedPixelWidth(htmlpart_GetAttr(members[i], "width"));
        leaves[i] = BuildLsetLeafFromFloatTable(members[i], st);
        if (!leaves[i]) { st->hardfail = 1; return FALSE; }
        weights[i] = ParsePercentForFloatWeight(htmlpart_GetAttr(members[i], "width"));
        fixed[i] = 0;
        if (px > 0) fixed[i] = px;
        else {	/* a lone icon wins over a percentage width, as it always has */
            long w = FloatTableSoleImageWidth(members[i]);
            if (w <= 0) w = LsetFixedContentWidth(leaves[i]);
            /* + ICONCELL_WIDTH_PAD: see its own comment (CellFixedPixelWidth,
               above) -- the same textview-embedded-border shortfall
               applies here too (live-confirmed against National Grid's
               gas-meter icon, 2026-08-20: 81px native, only 75px drawn
               without this pad). */
            if (w > 0 && w <= 400) fixed[i] = w + ICONCELL_WIDTH_PAD;
        }
        if (fixed[i] == 0) {
            allFixed = 0;
            if (weights[i] > 0) pctSum += weights[i]; else ++nUnweighted;
        }
    }
    for (i = 0; i < nm; ++i) {
        if (fixed[i] == 0 && weights[i] <= 0) {
            long rest = (pctSum < 100) ? (100 - pctSum) / nUnweighted : 1;
            weights[i] = (rest > 0) ? rest : 1;
        }
        if (fixed[i] > 0) weights[i] = 1;
    }

    /* Left floats in source order from the left edge, then (if every
       member is fixed) a filler for the leftover width, then right
       floats with the first one rightmost. The filler takes the
       surrounding cell's color (ApplyBgColorRecursive reaches it like
       any other uncolored leaf), which is the gap a browser shows
       between, say, two 290px review cards in a 600px column. */
    nc = 0;
    for (i = 0; i < nm; ++i)
        if (!sides[i]) { cells[nc].leaf = leaves[i]; cells[nc].weight = weights[i]; cells[nc].fixedpx = fixed[i]; ++nc; }
    if (allFixed) {
        cells[nc].leaf = MakeFillerLeaf(st);
        if (!cells[nc].leaf) return FALSE;
        cells[nc].weight = 1; cells[nc].fixedpx = 0; ++nc;
    }
    for (i = nm - 1; i >= 0; --i)
        if (sides[i]) { cells[nc].leaf = leaves[i]; cells[nc].weight = weights[i]; cells[nc].fixedpx = fixed[i]; ++nc; }
    row = BuildLsetChain(cells, nc, lsetview_MakeHorz, lsetview_MakeHorzFixed, st);
    if (!row) return FALSE;

    FlushPendingSpace(st); /* AddView doesn't collapse into text runs like InsertLiteral does */
    /* CORRECTION (2026-09-22, found live-testing): this is a THIRD
       text_AlwaysAddView table-embedding site (RenderTableAsLset's own
       row loop, above, is the other one that matters here) -- missed
       when the lsetscrollview routing was added there, so a pair of
       adjacent floated tables (e.g. two book-review blocks side by
       side, each with its own cover image) kept falling through to
       plain dataobject_ViewName(...) ("lsetview") regardless of
       row->minwidth, meaning the width-forcing place_inner/lsetscrlc.c
       mechanism never engaged for this shape -- confirmed live via
       bookrack.html: row->minwidth was genuinely composed correctly
       (580, verified via htmlatktest.test dump) but simply never
       consulted here, so ordinary lpair/DesiredSize reflow crushed the
       text column next to each cover image down to a handful of
       pixels. Same routing rule as RenderTableAsLset's row loop. */
    InsertRowView(st, row);

    ws->count = peek; /* discard the other members' still-queued entries, and any whitespace skipped past above -- all fully accounted for by the combined row just inserted */
    return TRUE;
}

/* <div> is not here: a browser gives it no margins, so it only starts
   and ends a line (EnsureLineBreak in htmlatk_Render's walker), where
   <p> leaves a blank line. Treating it as a paragraph turned
   "text<div><br /></div>link" into two blank lines (2026-09-27,
   bookrack.html's review cards). */
static int tag_is_para(const char *t)
{
    return strcmp(t, "p") == 0 || strcmp(t, "blockquote") == 0
        || strcmp(t, "h1") == 0 || strcmp(t, "h2") == 0 || strcmp(t, "h3") == 0
        || strcmp(t, "h4") == 0 || strcmp(t, "h5") == 0 || strcmp(t, "h6") == 0
        || strcmp(t, "dl") == 0;
}

static int CssLengthIsZero(const char *v);

/* Whether a paragraph-like tag's top and bottom margins are zero.
   A browser gives <p> and <h1>-<h6> a blank line above and below;
   templates cancel it with style="margin:0" (The Economist puts it on
   every <p> and <h1>, 2026-09-28), and a blank line there made every
   heading cell a line or two too tall. The shorthand is read as CSS
   does: "a" is all sides, "a b" is top/bottom a, "a b c" and
   "a b c d" have top a and bottom c. margin-top and margin-bottom
   override it. */
static void MarginSides(const struct htmlnode *n, int (*pred)(const char *), int *top, int *bot);

static void ParaMarginsZero(const struct htmlnode *n, int *topZero, int *botZero)
{
    MarginSides(n, CssLengthIsZero, topZero, botZero);
}

/* Whether one CSS margin length is worth a blank line: 8px or more
   (a bare number is pixels), 6pt, or half an em.  Anything else --
   auto, a percentage, a few pixels -- is not. */
static int CssMarginIsBlankLine(const char *v)
{
    char *end;
    double d;
    while (*v == ' ' || *v == '\t') ++v;
    d = strtod(v, &end);
    if (end == v || d <= 0.0) return 0;
    if (*end == '\0' || *end == ' ' || *end == '\t' || strncasecmp(end, "px", 2) == 0)
        return d >= 8.0;
    if (strncasecmp(end, "pt", 2) == 0) return d >= 6.0;
    if (strncasecmp(end, "em", 2) == 0 || strncasecmp(end, "rem", 3) == 0) return d >= 0.5;
    return 0;
}

/* Whether a <div>'s top and bottom margins each give a blank line.
   A <div> has no margin of its own (item 10), but templates space
   paragraph-like <div>s with one, style="margin-bottom:16px"; with no
   blank line those ran together (2026-11-30). */
static void DivMarginsBlank(const struct htmlnode *n, int *topBlank, int *botBlank)
{
    MarginSides(n, CssMarginIsBlankLine, topBlank, botBlank);
}

/* Applies pred to n's top and bottom margins, from the margin
   shorthand and the margin-top/margin-bottom longhands. */
static void MarginSides(const struct htmlnode *n, int (*pred)(const char *), int *topZero, int *botZero)
{
    char *sv;

    *topZero = *botZero = 0;
    sv = htmlpart_GetStyleProp(n, "margin");
    if (sv) {
        char *tok[4], *p = sv;
        int ntok = 0;
        while (ntok < 4) {
            while (*p == ' ' || *p == '\t') ++p;
            if (!*p || *p == '!') break;
            tok[ntok++] = p;
            while (*p && *p != ' ' && *p != '\t') ++p;
        }
        if (ntok > 0) {
            *topZero = pred(tok[0]);
            *botZero = pred(tok[ntok >= 3 ? 2 : 0]);
        }
        free(sv);
    }
    sv = htmlpart_GetStyleProp(n, "margin-top");
    if (sv) { *topZero = pred(sv); free(sv); }
    sv = htmlpart_GetStyleProp(n, "margin-bottom");
    if (sv) { *botZero = pred(sv); free(sv); }
}

/* A <div> whose only content is one <br> and whose line-height is
   tiny -- a template's few-pixel vertical spacer, e.g. bookrack.html's
   <div style="line-height: 5px;"><br /></div>. This renderer has no
   sub-line spacing, so a full blank line would be far too much; the
   div renders as a plain line break instead. */
static int IsTinySpacerDiv(const struct htmlnode *n)
{
    const struct htmlnode *c;
    int brs = 0;
    char *lh, *end;
    double v;
    int tiny;
    for (c = n->children; c; c = c->next) {
        if (htmlpart_IsText(c)) {
            long i;
            for (i = 0; i < c->textlen; ++i)
                if (!is_collapsible_space((unsigned char) c->text[i])) return 0;
        } else if (htmlpart_IsElement(c) && strcmp(c->tag, "br") == 0 && c->children == NULL) {
            ++brs;
        } else return 0;
    }
    if (brs != 1) return 0;
    lh = htmlpart_GetStyleProp(n, "line-height");
    if (!lh) return 0;
    v = strtod(lh, &end);
    while (*end == ' ') ++end;
    if (end == lh) tiny = 0;
    else if (strncasecmp(end, "px", 2) == 0) tiny = (v < 8.0);
    else if (*end == '\0' || strncasecmp(end, "em", 2) == 0) tiny = (v < 0.5);
    else tiny = 0;
    free(lh);
    return tiny;
}

/* The pixel height of a <div> that is only vertical space: a CSS
   height in pixels and no content but spaces, no-break spaces or one
   <br>; else 0.  MJML separates everything with these -- Amazon's
   <div style="height:12px;line-height:12px">&nbsp;</div> -- and each
   was a full blank text line (2026-11-16). */
static long SpacerDivHeight(const struct htmlnode *n)
{
    const struct htmlnode *c;
    char *hv;
    long h, i;
    int brs = 0;
    for (c = n->children; c; c = c->next) {
        if (htmlpart_IsText(c)) {
            for (i = 0; i < c->textlen; ++i) {
                unsigned char ch = (unsigned char) c->text[i];
                if (!is_collapsible_space(ch)) return 0;	/* includes no-break space */
            }
        } else if (htmlpart_IsElement(c) && strcmp(c->tag, "br") == 0 && !c->children && !brs) {
            ++brs;
        } else return 0;
    }
    hv = htmlpart_GetStyleProp(n, "height");
    if (!hv) return 0;
    h = ParseFixedPixelWidth(hv);
    free(hv);
    return (h > 0 && h <= 200) ? h : 0;
}

static int tag_is_suppressed(const char *t)
{
    return strcmp(t, "head") == 0 || strcmp(t, "title") == 0;
}

/* True for a CSS length that is zero: "0", "0px", "0 !important". */
static int CssLengthIsZero(const char *v)
{
    char *end;
    double d;
    while (*v == ' ' || *v == '\t') ++v;
    d = strtod(v, &end);
    return end != v && d == 0.0;
}

/* `display:none`/`visibility:hidden` (added to htmlpart.c's style
   property allowlist alongside this check, 2026-08-16): an
   industry-standard trick in commercial marketing email is a `<div
   style="display:none">short summary text</div>` right at the top of
   the body -- the "preheader" -- read only by the email client's
   inbox-list preview line, never meant to be visible in the opened
   message. Without this check that div rendered as ordinary visible
   body text (confirmed live, National Grid fixture, 2026-08-16: "We
   have helpful resources to help manage energy costs" at the very top
   of the rendered body, with no visible counterpart anywhere else in
   the source -- found while chasing a separate "too much whitespace"
   report, worth more on its own than the whitespace investigation that
   led to it). Checked once, right alongside tag_is_suppressed, so a
   hidden node's children are never even pushed onto the walk stack --
   same "skip structurally, don't half-render" treatment as any other
   suppressed content. */
static int NodeIsStyleHidden(const struct htmlnode *n)
{
    char *sv;
    int hidden = 0;

    sv = htmlpart_GetStyleProp(n, "display");
    if (sv) { if (value_contains_ci(sv, "none")) hidden = 1; free(sv); }
    if (!hidden) {
        sv = htmlpart_GetStyleProp(n, "visibility");
        if (sv) { if (value_contains_ci(sv, "hidden")) hidden = 1; free(sv); }
    }
    if (!hidden) {
        /* max-height:0 plus overflow:hidden is the other common way
           to hide a preheader (The Economist, 2026-09-28). */
        sv = htmlpart_GetStyleProp(n, "overflow");
        if (sv) {
            if (value_contains_ci(sv, "hidden")) {
                char *mh = htmlpart_GetStyleProp(n, "max-height");
                if (mh) { hidden = CssLengthIsZero(mh); free(mh); }
            }
            free(sv);
        }
    }
    return hidden;
}

/* An X11 color spec as CssColorToX11 produces it ("#rgb", "#rrggbb",
   or a common name) as 0-255 components. Returns 0 if unknown. */
static int ColorRGB(const char *c, int *r, int *g, int *b)
{
    static const struct { const char *name; int r, g, b; } names[] = {
        {"white", 255, 255, 255}, {"black", 0, 0, 0}, {"blue", 0, 0, 255},
        {"red", 255, 0, 0}, {"green", 0, 128, 0}, {"gray", 128, 128, 128},
        {"grey", 128, 128, 128}, {"silver", 192, 192, 192}, {"navy", 0, 0, 128},
        {"yellow", 255, 255, 0}, {"orange", 255, 165, 0}, {NULL, 0, 0, 0}
    };
    int i;
    unsigned int v;
    if (!c) return 0;
    if (c[0] == '#') {
        size_t n = strlen(c + 1);
        if ((n != 6 && n != 3) || strspn(c + 1, "0123456789abcdefABCDEF") != n) return 0;
        v = (unsigned int) strtoul(c + 1, NULL, 16);
        if (n == 6) { *r = (v >> 16) & 255; *g = (v >> 8) & 255; *b = v & 255; }
        else { *r = ((v >> 8) & 15) * 17; *g = ((v >> 4) & 15) * 17; *b = (v & 15) * 17; }
        return 1;
    }
    for (i = 0; names[i].name; ++i)
        if (strcasecmp(c, names[i].name) == 0) { *r = names[i].r; *g = names[i].g; *b = names[i].b; return 1; }
    return 0;
}

/* Relative luminance, 0..1 (WCAG's, with a plain gamma of 2). */
static double ColorLuminance(int r, int g, int b)
{
    double c[3];
    int i, v[3];
    v[0] = r; v[1] = g; v[2] = b;
    for (i = 0; i < 3; ++i) {
        double x = v[i] / 255.0;
        c[i] = x * x;	/* gamma 2 is close enough to sRGB's here */
    }
    return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
}

/* Whether text in color fg can be read on background bg: a WCAG
   contrast ratio of at least 2 (their minimum for body text is 4.5;
   this only needs to catch text that's effectively invisible). An
   unknown color counts as readable. */
#define READABLE_CONTRAST 2.0
static int ColorContrastAtLeast(const char *fg, const char *bg, double ratio)
{
    int r1, g1, b1, r2, g2, b2;
    double l1, l2;
    if (!ColorRGB(fg, &r1, &g1, &b1) || !ColorRGB(bg, &r2, &g2, &b2)) return 1;
    l1 = ColorLuminance(r1, g1, b1);
    l2 = ColorLuminance(r2, g2, b2);
    if (l1 < l2) { double t = l1; l1 = l2; l2 = t; }
    return (l1 + 0.05) / (l2 + 0.05) >= ratio;
}

static int ColorReadableOn(const char *fg, const char *bg)
{
    return ColorContrastAtLeast(fg, bg, READABLE_CONTRAST);
}

/* The default link color is held to a higher bar: pure blue on
   The Economist's #1A1A1A scores just over 2, and is hard to read
   there. Below it, links use LINK_COLOR_ON_DARK. */
#define LINK_CONTRAST 3.0
#define LINK_COLOR_ON_DARK "#8AB4F8"

/* Elements whose background-color this renderer does paint. */
static int IsTableCellTag(const char *t)
{
    return strcmp(t, "td") == 0 || strcmp(t, "th") == 0
        || strcmp(t, "tr") == 0 || strcmp(t, "table") == 0;
}

/* An element with a background color this renderer can't paint. */
static int HasUnpaintedBg(const struct htmlnode *n)
{
    char bgbuf[32];
    return !IsTableCellTag(n->tag) && NodeOwnBgColorX11(n, bgbuf, sizeof(bgbuf));
}

/* Pushes style marks for a node's tag-implied and style=-implied
   formatting; returns how many marks were pushed (for the matching
   POST to pop/finalize). Does not handle <a> (needs the href value
   captured separately, see the main loop) or <table>/<img> (handled
   entirely at PRE with no children walked, see the main loop). */
static int PushFormattingMarks(struct hax_state *st, const struct htmlnode *n)
{
    int count = 0;
    const char *t = n->tag;
    char *sv;

    /* A still-deferred collapsed space (see EmitTextRun/MaybeSpace)
       belongs to whatever content precedes this tag, not to the mark
       about to be opened -- flush it now so marks_push's recorded
       start position doesn't include it (it would otherwise land
       inside this tag's own children's first inserted text and get
       misattributed as this run's own leading character). */
    FlushPendingSpace(st);

    if (strcmp(t, "b") == 0 || strcmp(t, "strong") == 0) { count += marks_push(st, BoldSt); }
    if (strcmp(t, "i") == 0 || strcmp(t, "em") == 0) { count += marks_push(st, ItalicSt); }
    if (strcmp(t, "u") == 0) { count += marks_push(st, UnderlineSt); }
    if (strcmp(t, "tt") == 0 || strcmp(t, "code") == 0) { count += marks_push(st, FixedSt); }
    if (strcmp(t, "blockquote") == 0) { count += marks_push(st, QuoteSt); }
    if (strcmp(t, "sup") == 0) { count += marks_push(st, SupSt); }
    if (strcmp(t, "sub") == 0) { count += marks_push(st, SubSt); }

    if (strcmp(t, "font") == 0) {
        const char *color = htmlpart_GetAttr(n, "color");
        const char *size = htmlpart_GetAttr(n, "size");
        if (color && *color) { count += marks_push(st, AttrColorStyleFor("color", color)); }
        if (size && *size) { count += marks_push(st, FontSizeStyleFor(ParsePositiveInt(size, 3, 7))); }
    }

    /* A text color picked for a background this renderer can't paint
       is skipped when it's unreadable on what is painted, and the text
       keeps its surroundings' color: The Economist's "Watch now" is
       dark text on a white button (the link's own background-color,
       the color on a span inside it) in a dark cell, and drawn without
       the button it was invisible (2026-09-28). A readable one is kept -- the same message's
       "Visit Insider hub" is light text on a dark button in a dark
       cell. Table cells are the exception: their backgrounds are
       painted (lset bgcolor). */
    if (HasUnpaintedBg(n)) ++st->unpaintedDepth;	/* see the walk's POST */
    sv = htmlpart_GetStyleProp(n, "color");
    if (sv && st->unpaintedDepth > 0) {
        char cbuf[32];
        const char *c = CssColorToX11(sv, cbuf, sizeof(cbuf));
        if (c && !ColorReadableOn(c, st->paintedBg)) { free(sv); sv = NULL; }
    }
    if (sv) { count += marks_push(st, AttrColorStyleFor("color", sv)); free(sv); }
    sv = htmlpart_GetStyleProp(n, "background-color");
    if (sv) { count += marks_push(st, AttrColorStyleFor("background-color", sv)); free(sv); }
    /* "bold"/"bolder", or a numeric weight of 600 or more, the point
       where browsers switch to the bold face. Only the keyword used to
       count, so The Economist's font-weight:700 headings were regular. */
    sv = htmlpart_GetStyleProp(n, "font-weight");
    if (sv) { if (value_contains_ci(sv, "bold") || atoi(sv) >= 600) { count += marks_push(st, BoldSt); } free(sv); }
    sv = htmlpart_GetStyleProp(n, "font-style");
    if (sv) { if (value_contains_ci(sv, "italic") || value_contains_ci(sv, "oblique")) { count += marks_push(st, ItalicSt); } free(sv); }
    sv = htmlpart_GetStyleProp(n, "text-decoration");
    if (sv) { if (value_contains_ci(sv, "underline")) { count += marks_push(st, UnderlineSt); } free(sv); }
    sv = htmlpart_GetStyleProp(n, "font-size");
    if (sv) {
        if (strcasecmp(sv, "smaller") == 0) { count += marks_push(st, RelativeFontSizeStyleFor(0)); }
        else if (strcasecmp(sv, "larger") == 0) { count += marks_push(st, RelativeFontSizeStyleFor(1)); }
        else {
            long pt = ParseCssFontSizePoints(sv);
            if (pt > 0) { count += marks_push(st, PointSizeStyleFor(pt)); }
        }
        free(sv);
    }
    sv = htmlpart_GetStyleProp(n, "font-family");
    if (sv) {
        char family[200];
        if (ParseCssFontFamilyList(sv, family, sizeof(family))) {
            count += marks_push(st, FontFamilyStyleFor(family));
        }
        free(sv);
    }

    /* align="..." (the legacy presentation attribute, any element --
       see attr_allowed's comment) first, then style="text-align:...";
       pushing the attribute before the CSS property means a
       conflicting inline style, if both are somehow present on the
       same element, wins as the more specific/later-opened one, the
       same precedence a real browser gives an inline style over a
       presentation attribute.

       NOT on <table>, though: align="left"/"right" there is a
       genuinely different, older meaning -- "float this table" (real
       browsers treat it exactly like CSS float, and so does this
       renderer -- see TableFloatAlign/TryPairFloatedTables, the
       ENTIRE reason align is even allowlisted on <table> to begin
       with), not "justify the text inside it". Confirmed live,
       National Grid, 2026-08-20: the gas-meter text's wrapping
       <table align="right"> is the RIGHT half of exactly such a
       float pair (icon table floated left, this text table floated
       right) -- its own <td> inside separately, correctly declares
       text-align:left, but treating the OUTER table's align="right"
       as ALSO a justification signal fought that and won, right-
       justifying the whole paragraph (wdc: "why did that text right
       justify?"). align="center" on a <table> (never a float signal,
       see TableFloatAlign's own comment) is unaffected by this
       exclusion -- only left/right are ever ambiguous between the
       two meanings, and only on this one tag. */
    if (strcmp(n->tag, "table") != 0) {
        const char *av = htmlpart_GetAttr(n, "align");
        int ok;
        if (av && *av) {
            enum style_Justification j = ParseJustification(av, &ok);
            if (ok) { count += marks_push(st, JustificationStyleFor(j)); }
        }
    }
    sv = htmlpart_GetStyleProp(n, "text-align");
    if (sv) {
        int ok;
        enum style_Justification j = ParseJustification(sv, &ok);
        if (ok) { count += marks_push(st, JustificationStyleFor(j)); }
        free(sv);
    }

    return count;
}

/* The <img> a <p>/<div> opens with, if it floats left or right
   (style="float:..." or align="left|right"); *right says which. */
static const struct htmlnode *LeadingFloatImage(const struct htmlnode *blk, int *right)
{
    const struct htmlnode *c;
    for (c = blk->children; c; c = c->next) {
        char *fl;
        const char *side;
        if (htmlpart_IsText(c) && TextIsAllSpace(c)) continue;
        if (!htmlpart_IsElement(c) || strcmp(c->tag, "img") != 0) return NULL;
        fl = htmlpart_GetStyleProp(c, "float");
        side = fl ? fl : htmlpart_GetAttr(c, "align");
        *right = (side && strcasecmp(side, "right") == 0);
        if (!side || (!*right && strcasecmp(side, "left") != 0)) c = NULL;
        free(fl);
        return c;
    }
    return NULL;
}

/* An image's horizontal CSS margin in pixels: the one value of
   "margin: 7px", the second of "margin: 3px 7px" or longer forms. */
static long ImageHorizontalMargin(const struct htmlnode *img)
{
    char *mv = htmlpart_GetStyleProp(img, "margin");
    char *p, *end;
    long v[4];
    int n = 0;
    if (!mv) return 0;
    for (p = mv; *p && n < 4; ) {
        while (*p == ' ') ++p;
        if (!*p) break;
        v[n] = strtol(p, &end, 10);
        if (end == p) break;
        ++n;
        p = end;
        while (*p && *p != ' ') ++p;
    }
    free(mv);
    if (n == 0) return 0;
    return (n >= 2) ? v[1] : v[0];
}

/* A paragraph opening with a floated image: a browser wraps the text
   around the image; ATK text can't, so the image sat on the first
   line and everything after it flowed underneath (bookrack.html's The
   Writer's Life and Rediscover author photos, 2026-09-28). Renders
   the block instead as one row: the image in a fixed column on its
   side, the rest of the block's content in a text column beside it.
   That differs from a browser only when the text is taller than the
   image, where a browser wraps the remainder under it. Returns FALSE,
   with nothing inserted, if the image doesn't resolve or isn't a
   sensible column width; the caller then renders the block normally. */
static int TryRenderFloatImageBlock(struct hax_state *st, const struct htmlnode *blk,
                                    const struct htmlnode *img, int right)
{
    boolean beaconBlocked;
    char *hint = NULL;
    struct dataobject *dob = ResolveImageDataObject(st, img, &beaconBlocked, &hint);
    struct text *ct, *it;
    struct lset *textLeaf, *imgLeaf, *row;
    struct wleaf cells[2] = {{0}};
    long w, margin, len = 0, i;
    free(hint);
    if (!dob) return FALSE;
    w = class_IsTypeByName(class_GetTypeName(dob), "image") ? image_Width((struct image *) dob)
        : ParseFixedPixelWidth(htmlpart_GetAttr(img, "width"));
    if (w <= 0 || w > 400) { dataobject_Destroy(dob); return FALSE; }
    margin = ImageHorizontalMargin(img);
    if (margin < 0 || margin > 50) margin = 0;

    it = (struct text *) class_NewObject("text");
    ct = (struct text *) class_NewObject("text");
    imgLeaf = (struct lset *) class_NewObject("lset");
    textLeaf = (struct lset *) class_NewObject("lset");
    if (!it || !ct || !imgLeaf || !textLeaf) { st->hardfail = 1; return FALSE; }

    text_AlwaysAddView(it, 0, dataobject_ViewName(dob), dob);
    text_SetReadOnly(it, TRUE);
    imgLeaf->dobj = (struct dataobject *) it;
    strcpy(imgLeaf->dataname, "text");
    strcpy(imgLeaf->viewname, "htmllinkview");
    imgLeaf->padding = (int) margin;
    imgLeaf->valign = lset_VALIGN_TOP;

    {
        struct style *leftSt = JustificationStyleFor(style_LeftJustified);
        if (leftSt) text_SetGlobalStyle(ct, leftSt);
    }
    SetNextRenderContext(st, NULL, 0);
    if (!htmlatk_RenderAmbient(ct, 0, img->next, NULL, NULL, blk, st->resolver, st->resolverRock, &len, TRUE))
        st->hardfail = 1;
    /* The styles open around this block (e.g. the enclosing table's
       font-family/font-size) belong to st->dest's flow, which this
       separate text object isn't part of. */
    len = text_GetLength(ct);
    if (len > 0)
        for (i = 0; i < st->markcount; ++i)
            environment_WrapStyle(ct->rootEnvironment, 0, len, st->marks[i].style);
    text_SetReadOnly(ct, TRUE);
    textLeaf->dobj = (struct dataobject *) ct;
    strcpy(textLeaf->dataname, "text");
    strcpy(textLeaf->viewname, "htmllinkview");
    textLeaf->minwidth = TextMaxEmbeddedLsetMinwidth(ct);
    textLeaf->valign = lset_VALIGN_TOP;

    if (right) {
        cells[0].leaf = textLeaf; cells[0].weight = 1; cells[0].fixedpx = 0;
        cells[1].leaf = imgLeaf; cells[1].weight = 1; cells[1].fixedpx = w + 2 * margin + ICONCELL_WIDTH_PAD;
    } else {
        cells[0].leaf = imgLeaf; cells[0].weight = 1; cells[0].fixedpx = w + 2 * margin + ICONCELL_WIDTH_PAD;
        cells[1].leaf = textLeaf; cells[1].weight = 1; cells[1].fixedpx = 0;
    }
    row = BuildLsetChain(cells, 2, lsetview_MakeHorz, lsetview_MakeHorzFixed, st);
    if (!row) return FALSE;

    FlushPendingSpace(st);
    InsertRowView(st, row);
    return TRUE;
}

/* A column's width as a percentage, if n is an inline-block with a
   CSS width in percent (display:inline-block; width:25%), else 0. */
static long InlineBlockPercent(const struct htmlnode *n)
{
    char *d, *w;
    long pct = 0;
    if (!htmlpart_IsElement(n) || strcmp(n->tag, "div") != 0) return 0;
    d = htmlpart_GetStyleProp(n, "display");
    w = htmlpart_GetStyleProp(n, "width");
    if (d && strcasecmp(d, "inline-block") == 0 && w && strchr(w, '%'))
        pct = strtol(w, NULL, 10);
    free(d);
    free(w);
    return (pct > 0 && pct <= 100) ? pct : 0;
}

/* Side-by-side columns: a block whose content is two or more
   inline-block <div>s with percentage widths totalling at most 100%,
   which a browser lays out in one row.  MJML builds every multi-column
   section this way, with an equivalent table only inside Outlook's
   conditional comments (which the parser drops): Amazon's product row
   is a 25% image column beside a 75% description column, and each
   stacked on its own line (2026-11-16).  Rendered as one row of
   columns weighted by their percentages, each column's content walked
   into its own text as a cell's is.  Returns FALSE, with nothing
   inserted, if blk isn't that shape. */
#define IBCOL_MAX 8
static int TryRenderInlineBlockColumns(struct hax_state *st, const struct htmlnode *blk)
{
    const struct htmlnode *c, *cols[IBCOL_MAX];
    struct wleaf cells[IBCOL_MAX];
    long pct[IBCOL_MAX], total = 0;
    int n = 0, i;
    struct lset *row;

    for (c = blk->children; c; c = c->next) {
        if (htmlpart_IsText(c) && TextIsAllSpace(c)) continue;
        if (n >= IBCOL_MAX || (pct[n] = InlineBlockPercent(c)) == 0) return FALSE;
        if (NodeIsStyleHidden(c)) return FALSE;
        total += pct[n];
        cols[n++] = c;
    }
    if (n < 2 || total > 100) return FALSE;

    for (i = 0; i < n; ++i) {
        struct text *ct = (struct text *) class_NewObject("text");
        struct lset *leaf = (struct lset *) class_NewObject("lset");
        struct style *leftSt = JustificationStyleFor(style_LeftJustified);
        long len = 0, k;

        if (!ct || !leaf) { st->hardfail = 1; return FALSE; }
        if (leftSt) text_SetGlobalStyle(ct, leftSt);
        SetNextRenderContext(st, NULL, 0);
        if (!htmlatk_RenderAmbient(ct, 0, cols[i]->children, NULL, NULL, cols[i],
                                   st->resolver, st->resolverRock, &len, TRUE))
            st->hardfail = 1;
        /* as in TryRenderFloatImageBlock: the styles open around the
           block belong to st->dest's flow */
        len = text_GetLength(ct);
        if (len > 0)
            for (k = 0; k < st->markcount; ++k)
                environment_WrapStyle(ct->rootEnvironment, 0, len, st->marks[k].style);
        text_SetReadOnly(ct, TRUE);
        leaf->dobj = (struct dataobject *) ct;
        strcpy(leaf->dataname, "text");
        strcpy(leaf->viewname, "htmllinkview");
        leaf->minwidth = TextMaxEmbeddedLsetMinwidth(ct);
        leaf->valign = lset_VALIGN_TOP;
        cells[i].leaf = leaf;
        cells[i].weight = pct[i];
        cells[i].fixedpx = 0;
        cells[i].px = 0;
    }
    row = BuildLsetChain(cells, n, lsetview_MakeHorz, lsetview_MakeHorzFixed, st);
    if (!row) return FALSE;
    EnsureLineBreak(st);
    FlushPendingSpace(st);
    InsertRowView(st, row);
    EnsureLineBreak(st);
    return TRUE;
}

/* The public entry point wraps this with no ambient nodes. They exist
   for BuildLsetCell: a <table>, <tr> or <td> node is consumed by the
   table-building machinery and never walked here, so its own style
   (Book Rack's font-size:20px on the <table> around "FEATURED TITLES",
   2026-08-20) has to be opened for the cell's whole content: table,
   then row, then cell, so the nearest wins. A <th> also gets a
   browser's bold, centered defaults before its own style.

   Outside those, a nested walk (nested) reopens the styles handed off
   by SetNextRenderContext: everything inheritable that was open where
   the cell or block sits, filtered at a table in quirks mode. That
   once stopped at the cell's own table and cell (a 2026-08-20 judgment
   that nothing several levels up mattered); LinkedIn's <body> font and
   the 2026-11-14 audit (html-mail-rendering-design.md, "Context across
   the build paths") showed otherwise. */
static boolean htmlatk_RenderAmbient(struct text *dest, long pos, const struct htmlnode *root,
    const struct htmlnode *ambientTable, const struct htmlnode *ambientRow,
    const struct htmlnode *ambientCell,
    htmlatk_ImageResolver resolver, void *resolverRock, long *lengthOut, int nested)
{
    struct hax_state st;
    struct hax_walkstack ws;
    long startpos = pos;
    int ambientOpened = 0;

    InitStyles();

    st.dest = dest;
    st.pos = pos;
    st.anyContent = (pos > 0) ? 1 : 0;
    st.spacePending = 0;
    st.trailingNL = 2; /* don't force a leading break at the very start */
    st.predepth = 0;
    st.list = NULL; st.listcount = 0; st.listcap = 0;
    st.marks = NULL; st.markcount = 0; st.markcap = 0;
    st.pending = NULL; st.pendingcount = 0; st.pendingcap = 0;
    st.resolver = resolver;
    st.resolverRock = resolverRock;
    st.hardfail = 0;
    st.nested = nested;
    st.ambientDepth = 0;
    st.unpaintedDepth = 0;
    st.backdrop = NULL;
    strcpy(st.paintedBg, "#ffffff");
    if (nested && NextRenderPaintedBg[0]) strcpy(st.paintedBg, NextRenderPaintedBg);
    NextRenderPaintedBg[0] = '\0';
    st.quirks = nested ? NextRenderQuirks : !htmlpart_LastParseHadDoctype();
    st.cell = ambientCell;
    /* Inherited styles outermost, then the table, row and cell, so
       each nearer one wins. */
    if (nested) {
        int i;
        for (i = 0; i < NextRenderStyleCount; ++i)
            ambientOpened += marks_push(&st, NextRenderStyles[i]);
    }
    NextRenderStyleCount = 0;

    if (ambientTable) ambientOpened += PushFormattingMarks(&st, ambientTable);
    if (ambientRow) ambientOpened += PushFormattingMarks(&st, ambientRow);
    if (ambientCell && strcmp(ambientCell->tag, "th") == 0) {
        /* A browser's defaults for a header cell. */
        ambientOpened += marks_push(&st, BoldSt);
        ambientOpened += marks_push(&st, JustificationStyleFor(style_Centered));
    }
    if (ambientCell) ambientOpened += PushFormattingMarks(&st, ambientCell);

    ws.items = NULL; ws.count = 0; ws.cap = 0;
    ws_push_siblings(&ws, root);

    while (ws.count > 0) {
        struct hax_walkitem item = ws.items[--ws.count];
        const struct htmlnode *n = item.node;

        if (!item.post) {
            if (n->type == HTMLPART_TEXT) {
                EmitTextRun(&st, n->text, n->textlen, st.predepth > 0);
                continue;
            }
            /* ELEMENT */
            if (tag_is_suppressed(n->tag)) continue;
            if (NodeIsStyleHidden(n)) continue;
            if (strcmp(n->tag, "a") == 0 && LinkButtonDepth == 0 && LinkIsButton(n)
                && RenderLinkButton(&st, n))
                continue;

            if (strcmp(n->tag, "table") == 0) {
                const struct htmlnode *cellChildren;
                const struct htmlnode *cellNode;
                const char *floatAlign = TableFloatAlign(n);
                /* A table with its own declared pixel width= is NOT a
                   no-op wrapper either, same reasoning as floatAlign
                   just below: real visual/layout intent, not a
                   structural no-op. Found live 2026-09-20 testing the
                   LinkedIn fixture: its whole-message "content well"
                   table (<table width="512">, the ONLY pixel-width
                   table anywhere in that message) is exactly a 1x1
                   wrapper shape (one row, one cell) -- flattening it
                   away here, before BuildLsetGrid/BuildLsetChain's own
                   width=/minwidth composition ever runs, silently
                   discarded the width declaration entirely, the same
                   way it would silently discard align="left"/"right"
                   without the floatAlign exemption right below. */
                int tableHasPixelWidth = ParseFixedPixelWidth(htmlpart_GetAttr(n, "width")) > 0;
                /* An align="left"/"right" table is NOT a no-op wrapper
                   even when it would otherwise structurally qualify
                   (single row/single cell, exactly the National Grid
                   icon table's own shape) -- its align IS the visual
                   intent TableIsTrivialWrapper's comment says a 1x1
                   wrapper never carries, so it must survive as a
                   distinct unit for TryPairFloatedTables below instead
                   of being flattened into the surrounding flow. See
                   this file's floated-adjacent-tables section header
                   comment (above BuildLsetLeafFromFloatTable) for the
                   full root-cause writeup. */
                /* A colored wrapper around inline content alone (no
                   table inside) is built as a real table instead, so
                   its content sits on its color: The Economist's
                   "desktop" ad link, a centered link in a #1A1A1A
                   cell, landed on the white page (2026-09-28). The
                   content is small, so this can't bring back the one-
                   huge-view problem flattening avoids. Only with a
                   percentage width, though: without one the wrapper is
                   a button a browser shrinks to its label (LinkedIn's
                   width="auto" "See more"), and as a table here it
                   would stretch into a full-width colored bar.
                   Likewise an uncolored wrapper of inline content
                   inside a colored block: flattened, its content is
                   message text, which nothing paints, so it showed on
                   white amid The Economist's gray and dark column (its
                   second "desktop" ad, 2026-11-14). As a table it
                   takes the surrounding color, so no bar can show. */
                char wrapbg[32];
                const char *tw = htmlpart_GetAttr(n, "width");
                if (!floatAlign && !tableHasPixelWidth && TableIsTrivialWrapper(n, &cellChildren, &cellNode)
                    && !HasSideBorder(n) && !HasSideBorder(cellNode)
                    && !(tw && strchr(tw, '%') && WrapperBgColor(n, cellNode, wrapbg, sizeof(wrapbg))
                         && !NodesContainTable(cellChildren))
                    && !(AmbientHasBg(&st) && !NodesContainTable(cellChildren)
                         && !WrapperBgColor(n, cellNode, wrapbg, sizeof(wrapbg)))) {
                    /* A table is a block: its content starts and ends
                       a line even when the table itself is flattened. */
                    EnsureLineBreak(&st);
                    /* 1x1 no-op wrapper table -- see TableIsTrivialWrapper's
                       own comment. Inline its cell's children directly
                       instead of building an lset for it at all. n's and
                       its sole cell's own style="..."/align="..." still
                       need applying, though -- a bare "no lset" skip
                       used to drop both silently (neither the table nor
                       its cell otherwise ever reaches PushFormattingMarks
                       for this shape, unlike every other element type,
                       and unlike BuildLsetCell's own ambient-node
                       treatment for the general multi-row case -- see
                       htmlatk_RenderAmbient's own comment). Confirmed
                       live, Book Rack's "FEATURED TITLES" banner: a 1x1
                       wrapper exactly this shape, <td align="center">
                       around a single <a>, wdc: "Centered text isn't."
                       Opened/closed via the exact same open-marks-then-
                       push-a-POST-item shape every ordinary element
                       below uses (n's POST event, once cellChildren are
                       fully walked, falls through to the same
                       unconditional marks_finalize every other tag's
                       POST already does -- "table" matches none of that
                       switch's specific cases, so nothing extra fires
                       for it there); both nodes' marks share n's single
                       POST event since only the COUNT closed there
                       matters, not which node it's nominally attached
                       to. */
                    int opened = PushFormattingMarks(&st, n) + PushFormattingMarks(&st, cellNode);
                    /* A colored wrapper's background still has to reach
                       the tables inside it (The Economist's header,
                       2026-09-28: <table bgcolor="#0D0D0D"> around a
                       two-cell table left white date text on a white
                       page). Keeping the wrapper as a table instead
                       brought back the one-huge-view problem above for
                       five fixtures. Popped at n's POST event. */
                    if (st.ambientDepth < HAX_AMBIENT_MAX
                        && WrapperAmbient(n, cellNode, &st.ambient[st.ambientDepth]))
                        ++st.ambientDepth;
                    /* No leaf holds a flattened cell's padding, so its
                       vertical padding becomes spacer rows in the
                       ambient color, inside the table's own borders.
                       The bottom ones come at n's POST event. */
                    {
                        long pad[4];
                        InsertTableBorder(&st, n, "border-top");
                        TableCssPadding(n, pad);
                        InsertRuleRow(&st, "", pad[0]);
                        InsertTableBorder(&st, cellNode, "border-top");
                        CellCssPadding(cellNode, pad);
                        InsertRuleRow(&st, "", pad[0]);
                    }
                    ws_push(&ws, n, 1, opened);
                    ws_push_siblings(&ws, cellChildren);
                    continue;
                }
                if (floatAlign && TryPairFloatedTables(&st, n, floatAlign, &ws)) {
                    continue;
                }
                /* Every table builds via lset now -- no more routing
                   decision (the earlier hybrid, and the colspan/rowspan
                   check that drove it, are gone as of 2026-08-16; see
                   this file's header comment and htmlatk.h's judgment-
                   call log). BuildLsetGrid/RenderTableAsLset degrade
                   gracefully (hardfail recorded, nothing inserted) for
                   a structurally degenerate table with no real rows.
                   A floated table with no pairable sibling (TryPair-
                   FloatedTables returned FALSE) also lands here --
                   still renders its own content as an ordinary single-
                   column row instead of vanishing, just without a
                   partner to sit beside. */
                if (!RenderTableAsLset(&st, n)) { /* hardfail already recorded */ }
                continue;
            }
            if (strcmp(n->tag, "img") == 0) {
                RenderImageInline(&st, n);
                continue;
            }
            if (strcmp(n->tag, "br") == 0) {
                st.spacePending = 0;
                text_AlwaysInsertCharacters(st.dest, st.pos, "\n", 1);
                ++st.pos; st.anyContent = 1; st.trailingNL = (st.trailingNL < 2) ? st.trailingNL + 1 : 2;
                continue;
            }
            if (strcmp(n->tag, "hr") == 0) {
                /* A browser's default <hr>: a 2px gray inset line with
                   0.5em margins, 8px in Thunderbird. A paragraph break
                   on each side, a blank line, put 13px too much above
                   and below it (LinkedIn's divider, 2026-11-16). The
                   top margin collapses into a paragraph break already
                   there, as a browser's margins do. */
                int gap = st.anyContent && st.trailingNL >= 2;
                EnsureLineBreak(&st);
                if (!gap) InsertRuleRow(&st, "", HR_MARGIN);
                InsertRuleRow(&st, "#A0A0A0", 2);
                InsertRuleRow(&st, "", HR_MARGIN);
                EnsureLineBreak(&st);
                continue;
            }
            if (strcmp(n->tag, "div") == 0 && TryRenderInlineBlockColumns(&st, n)) {
                continue;
            }
            /* An empty <p> or <div> drawn only for its border: a
               divider, as rule rows (a browser's border-top or
               -bottom line), not a paragraph break.  Amazon's between
               the tracker and the shipment details is <p style=
               "border-top:solid 1px #BBBFBF;margin:0px auto"></p>,
               which vanished, leaving only space (2026-11-16). */
            if (BlockHasRuleBorder(n) && CellIsEmpty(n)) {	/* CellIsEmpty: its content */
                char ct[32], cb[32];
                long top = CssBorderSide(n, "border-top", ct, sizeof(ct));
                long bot = CssBorderSide(n, "border-bottom", cb, sizeof(cb));
                if (top > 0 || bot > 0) {
                    EnsureLineBreak(&st);
                    if (top > 0) InsertRuleRow(&st, ct, top);
                    if (bot > 0) InsertRuleRow(&st, cb, bot);
                    EnsureLineBreak(&st);
                    continue;
                }
            }
            if (strcmp(n->tag, "p") == 0 || strcmp(n->tag, "div") == 0) {
                int right;
                const struct htmlnode *fimg = LeadingFloatImage(n, &right);
                if (fimg) {
                    int isP = (strcmp(n->tag, "p") == 0);
                    if (isP) EnsureParaBreak(&st); else EnsureLineBreak(&st);
                    if (TryRenderFloatImageBlock(&st, n, fimg, right)) {
                        if (isP) EnsureParaBreak(&st); else EnsureLineBreak(&st);
                        continue;
                    }
                }
            }
            if (strcmp(n->tag, "ul") == 0) { EnsureParaBreak(&st); listctx_push(&st, 0); }
            else if (strcmp(n->tag, "ol") == 0) { EnsureParaBreak(&st); listctx_push(&st, 1); }
            else if (strcmp(n->tag, "li") == 0) { emit_li_marker(&st); }
            else if (strcmp(n->tag, "dt") == 0) { EnsureLineBreak(&st); }
            else if (strcmp(n->tag, "dd") == 0) { EnsureLineBreak(&st); InsertLiteral(&st, "    "); }
            else if (strcmp(n->tag, "pre") == 0) { EnsureParaBreak(&st); ++st.predepth; }
            else if (strcmp(n->tag, "body") == 0) {
                /* The page color, e.g. LinkedIn's gray around its
                   white card; text views paint no background, so it
                   reaches only the tables, like a <div>'s. Popped at
                   the POST event. */
                struct hax_ambient a;
                if (NodeOwnBgColorX11(n, a.bg, sizeof(a.bg)) && st.ambientDepth < HAX_AMBIENT_MAX) {
                    long pad[4];
                    a.maxwidth = 0;
                    a.halign = lset_HALIGN_NONE;
                    a.padleft = a.padright = 0;
                    a.side = lset_HALIGN_NONE;
                    st.ambient[st.ambientDepth++] = a;
                    /* Its top padding as a band of that color: the
                       gray above LinkedIn's card (padding-top: 8px).
                       The bottom padding comes at the POST event. */
                    CellCssPadding(n, pad);
                    InsertRuleRow(&st, a.bg, pad[0]);
                }
            }
            else if (strcmp(n->tag, "div") == 0) {
                struct hax_ambient a;
                EnsureLineBreak(&st);
                if (IsTinySpacerDiv(n)) continue;	/* no children, no close */
                {
                    long sh = SpacerDivHeight(n);
                    if (sh > 0) {
                        InsertRuleRow(&st, "", sh);
                        EnsureLineBreak(&st);
                        continue;
                    }
                }
                {
                    int topBlank, botBlank;
                    DivMarginsBlank(n, &topBlank, &botBlank);
                    if (topBlank) EnsureParaBreak(&st);
                }
                /* Popped at the div's POST event. */
                if (DivAmbient(n, &a) && st.ambientDepth < HAX_AMBIENT_MAX)
                    st.ambient[st.ambientDepth++] = a;
            }
            else if (tag_is_para(n->tag)) {
                int topZero, botZero;
                ParaMarginsZero(n, &topZero, &botZero);
                if (topZero) EnsureLineBreak(&st); else EnsureParaBreak(&st);
            }

            {
                int opened = 0;
                if (strcmp(n->tag, "a") == 0) {
                    const char *href = htmlpart_GetAttr(n, "href");
                    if (href && *href) {
                        struct style *ls = NULL;
                        FlushPendingSpace(&st); /* see PushFormattingMarks's own note */
                        if (LinkTemplateSt) {
                            ls = style_New();
                            if (ls) {
                                char *td = htmlpart_GetStyleProp(n, "text-decoration");
                                style_Copy(LinkTemplateSt, ls);
                                style_AddAttribute(ls, "href", (char *) href);
                                /* <a style="text-decoration: none">, as
                                   on LinkedIn's buttons: no underline. */
                                if (td && value_contains_ci(td, "none"))
                                    style_UseOldUnderline(ls);
                                free(td);
                                /* Link blue is unreadable on a dark
                                   cell (The Economist's black footer,
                                   2026-09-28); a browser's default
                                   stays readable there, so use a
                                   light blue. */
                                if (!ColorContrastAtLeast("blue", st.paintedBg, LINK_CONTRAST))
                                    style_AddAttribute(ls, "color", LINK_COLOR_ON_DARK);
                            }
                        }
                        opened += marks_push(&st, ls);
                    }
                    /* The link's own style="color:..." etc., inside
                       the link style so it overrides the link blue. */
                    opened += PushFormattingMarks(&st, n);
                } else {
                    opened = PushFormattingMarks(&st, n);
                }
                if (HasUnpaintedBg(n) && SoleImageChild(n)) st.backdrop = n;
                ws_push(&ws, n, 1, opened);
            }
            if (n->children) ws_push_siblings(&ws, n->children);
        } else {
            /* POST */
            /* Every element that reaches POST went through
               PushFormattingMarks at PRE (the ambient table/td nodes
               never do, and are table tags anyway). */
            if (HasUnpaintedBg(n) && st.unpaintedDepth > 0) --st.unpaintedDepth;
            if (strcmp(n->tag, "a") == 0) {
                if (item.marksOpened > 0 && st.markcount >= (long) item.marksOpened) {
                    struct hax_mark *m = &st.marks[st.markcount - item.marksOpened];
                    if (st.pos == m->start) {
                        const char *href = htmlpart_GetAttr(n, "href");
                        if (href && *href) InsertLiteral(&st, (char *) href);
                    }
                }
            } else if (strcmp(n->tag, "ul") == 0 || strcmp(n->tag, "ol") == 0) {
                EnsureParaBreak(&st); listctx_pop(&st);
            } else if (strcmp(n->tag, "li") == 0 || strcmp(n->tag, "dt") == 0 || strcmp(n->tag, "dd") == 0) {
                EnsureLineBreak(&st);
            } else if (strcmp(n->tag, "pre") == 0) {
                --st.predepth; EnsureParaBreak(&st);
            } else if (strcmp(n->tag, "body") == 0) {
                char buf[32];
                if (st.ambientDepth > 0 && NodeOwnBgColorX11(n, buf, sizeof(buf))) {
                    long pad[4];
                    CellCssPadding(n, pad);
                    InsertRuleRow(&st, buf, pad[2]);
                    --st.ambientDepth;
                }
            } else if (strcmp(n->tag, "div") == 0) {
                struct hax_ambient a;
                int topBlank, botBlank;
                DivMarginsBlank(n, &topBlank, &botBlank);
                if (botBlank) EnsureParaBreak(&st); else EnsureLineBreak(&st);
                if (st.ambientDepth > 0 && DivAmbient(n, &a)) --st.ambientDepth;
            } else if (strcmp(n->tag, "table") == 0) {
                /* Only a flattened wrapper table gets a POST event;
                   undo its ambient push, if it made one. */
                const struct htmlnode *cc, *cn;
                struct hax_ambient a;
                EnsureLineBreak(&st);
                if (TableIsTrivialWrapper(n, &cc, &cn)) {
                    long pad[4];
                    CellCssPadding(cn, pad);
                    InsertRuleRow(&st, "", pad[2]);
                    InsertTableBorder(&st, cn, "border-bottom");
                    TableCssPadding(n, pad);
                    InsertRuleRow(&st, "", pad[2]);
                    InsertTableBorder(&st, n, "border-bottom");
                    if (st.ambientDepth > 0 && WrapperAmbient(n, cn, &a))
                        --st.ambientDepth;
                }
            } else if (tag_is_para(n->tag)) {
                int topZero, botZero;
                ParaMarginsZero(n, &topZero, &botZero);
                if (botZero) EnsureLineBreak(&st); else EnsureParaBreak(&st);
            }
            marks_finalize(&st, item.marksOpened);
        }
    }

    /* Close the ambient table/td marks opened above, exactly the way
       marks_finalize closes any other node's marks at its own POST
       event -- there is no POST event for the ambient nodes
       themselves (they were never pushed onto the walk stack, only
       used for their style), so this call stands in for that,
       spanning the entire root..final-pos range instead of one node's
       subtree. */
    marks_finalize(&st, ambientOpened);

    free(ws.items);
    free(st.list);
    free(st.marks);

    /* Only now, with every character/view already inserted and
       nothing left to insert, is it safe to actually materialize the
       recorded style spans -- see marks_finalize's comment. */
    ApplyPendingStyles(&st);
    free(st.pending);
    SettleViewLines(&st, startpos);

    if (lengthOut) *lengthOut = st.pos - startpos;
    return !st.hardfail;
}

boolean htmlatk_Render(struct text *dest, long pos, const struct htmlnode *root,
                        htmlatk_ImageResolver resolver, void *resolverRock, long *lengthOut)
{
    return htmlatk_RenderAmbient(dest, pos, root, NULL, NULL, NULL, resolver, resolverRock, lengthOut, FALSE);
}

/* ==================================================================== *
 * Gate 4: click handling
 * ==================================================================== */

char *htmlatk_LinkAt(struct text *t, long pos)
{
    struct environment *env;
    char *href;

    if (!t || pos < 0) return NULL;
    env = environment_GetInnerMost(t->rootEnvironment, pos);
    while (env) {
        if (env->type == environment_Style && env->data.style) {
            href = style_GetAttribute(env->data.style, "href");
            if (href) return dupstr(href);
        }
        env = (struct environment *) environment_GetParent(env);
    }
    return NULL;
}

boolean htmlatk_TextHasLink(struct text *t)
{
    struct environment *env;
    long pos, len, runlen = 0;

    if (!t) return FALSE;
    len = text_GetLength(t);
    for (pos = 0; pos < len; pos += (runlen > 0 ? runlen : 1)) {
        env = environment_GetInnerMost(t->rootEnvironment, pos);
        while (env) {
            if (env->type == environment_Style && env->data.style &&
                style_GetAttribute(env->data.style, "href"))
                return TRUE;
            env = (struct environment *) environment_GetParent(env);
        }
        runlen = environment_GetNextChange(t->rootEnvironment, pos);
    }
    return FALSE;
}

void htmlatk_LaunchURL(const char *url)
{
    char *cmd;
    size_t need;
    const char *p;
    char *q;
    FILE *fp;

    if (!url || !*url) return;

    /* "open '<shell-quoted url>'" -- see htmlatk.h's popen-safety
       note. Every literal single quote in url is replaced with the
       standard '\'' escape (close quote, escaped quote, reopen
       quote), so the shell never sees an unescaped byte from url. */
    need = strlen("open ''") + 1;
    for (p = url; *p; ++p) need += (*p == '\'') ? 4 : 1;
    cmd = (char *) malloc(need);
    if (!cmd) return;
    strcpy(cmd, "open '");
    q = cmd + strlen(cmd);
    for (p = url; *p; ++p) {
        if (*p == '\'') { strcpy(q, "'\\''"); q += 4; }
        else *q++ = *p;
    }
    strcpy(q, "'");

    fp = popen(cmd, "r");
    if (fp) pclose(fp);
    free(cmd);
}

void htmlatk_HandleLinkHit(struct textview *self, struct view *hitResult,
                            enum view_MouseAction action, long x, long y)
{
    struct im *im;
    struct view *vptr = NULL;
    long pos;
    char *href;
    char msgbuf[512];
    boolean onEmbeddedView = (hitResult != (struct view *) self);
    boolean isLeft;

    if (!text_GetReadOnly((struct text *) textview_GetDataObject(self))) return;

    /* Two different click shapes, acted on at two different stages of
       the gesture:

       Plain text (hitResult==self, the ordinary case): act on
       LeftUp/RightUp, same as ever -- GetDotLength()==0 still guards
       against hijacking a genuine drag-select of the visible link
       text on the left button (see this file's history for why); no
       equivalent guard exists or is needed for the right button (see
       this function's declaration comment in htmlatk.h).

       An embedded view under the click (hitResult!=self -- e.g. an
       <a href><img></a>'s image): act on LeftDown/RightDown instead.
       Found live 2026-09-16 via lldb, tracing a real click end to
       end: textview__Hit (textv.c) delegates a Down click straight
       into the embedded view's own Hit() -- here, an "imagev"
       instance (src/atk/image/imagev.c), whose own Hit() requests
       input focus for itself on first click. Something about that
       focus change means the X server's matching ButtonRelease never
       makes it back through xim__Hit's normal view_Hit(topLevel,...)
       redispatch -- confirmed by breakpointing xim__Hit itself: the
       Down event's full delegation chain (xim__Hit -> t822view__Hit
       or htmllinkview__Hit -> this function) fires exactly once as
       expected, then nothing fires again for the click's Up half, not
       even at the raw dispatch entry point. This is a pre-existing
       core-ATK behavior (imagev.c, untouched by this project), not
       something introduced here -- worked around, not fixed, by
       acting on Down instead for this case. Safe to do unconditionally
       (no drag-guard needed): there's no coherent "drag to select part
       of an image" gesture the way there is for text, and plain text
       never delegates to an embedded child on Down in the first place
       (textview__Hit again), so this branch is simply never taken for
       an ordinary text click/drag. */
    if (onEmbeddedView) {
        if (action != view_LeftDown && action != view_RightDown) return;
    } else {
        if (action != view_LeftUp && action != view_RightUp) return;
        if (action == view_LeftUp && textview_GetDotLength(self) != 0) return;
    }
    isLeft = (action == view_LeftUp || action == view_LeftDown);

    pos = textview_Locate(self, x, y, &vptr);

    href = htmlatk_LinkAt((struct text *) textview_GetDataObject(self), pos);
    if (!href) return;

    if (isLeft) {
        message_DisplayString((struct view *) self, 0, href);
        htmlatk_LaunchURL(href);
    } else {
        im = view_GetIM((struct view *) self);
        if (im) {
            FILE *cf = im_ToCutBuffer(im);
            if (cf) {
                fputs(href, cf);
                im_CloseToCutBuffer(im, cf);
                /* No space after the colon: the message line is a
                   single fixed-height line (frame.c's
                   CalculateLineHeight has no content-driven growth
                   path this feature exercises) that word-wraps rather
                   than clips, so a long URL's own start already
                   scrolls out of view below the visible line -- found
                   live 2026-09-16. Every character saved before the
                   URL starts is one more of it actually visible. */
                snprintf(msgbuf, sizeof(msgbuf), "Copied:%s", href);
                message_DisplayString((struct view *) self, 0, msgbuf);
            }
        }
    }
    free(href);
}
