/* printfont: metrics for the PDF standard 14 fonts, loaded from AFM
   files, and the table that maps Andrew font families onto them.
   Returned structures are cached for the life of the process, so
   callers may compare them by pointer. */

#define printfont_PLAIN 0
#define printfont_BOLD 1	/* same values as fontdesc_Bold/Italic */
#define printfont_ITALIC 2

struct printfont {
    char *basefont;		/* PDF/PostScript name, e.g. "Times-Roman" */
    char *family;		/* "Times", "Helvetica", "Courier", "Symbol", ... */
    int face;			/* 0 plain, 1 italic, 2 bold, 3 bold italic */
    boolean symbolic;		/* Symbol, ZapfDingbats: built-in encoding */
    boolean fallback;		/* AFM unreadable: Courier metrics in use */
    short widths[256];		/* 1/1000 em, by byte (WinAnsi, or the font's own) */
    short ascender, descender;	/* descender is negative */
    short capheight, xheight;
    short underlinepos;		/* negative: below the baseline */
    short underlinethick;
    int resid;			/* small unique id, for device resource names */
};

package printfont {
classprocedures:
    Lookup(char *family, long style) returns struct printfont *;
    LookupByName(char *basefont) returns struct printfont *;
    CharWidth(struct printfont *f, int ch, double size) returns double;
    StringWidth(struct printfont *f, char *bytes, long len, double size) returns double;
    Ascent(struct printfont *f, double size) returns double;
    Descent(struct printfont *f, double size) returns double;
    UnderlinePosition(struct printfont *f, double size) returns double;
    UnderlineThickness(struct printfont *f, double size) returns double;
};
