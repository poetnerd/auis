#ifndef _txtvpse_H
#define _txtvpse_H
/* The text-printing interface: what an inset hands to a textview that is
   laying out a document for a printdev. A view returns a pointer to one of
   these from GetDevPrintInterface("text"). */

struct style;
struct bpv;
struct dataobject;
struct textview;

enum textview_insettype {
    textview_StitchText,	/* lay out a textview inline, as if part of the parent */
    textview_StitchString,	/* lay out a malloc'd string inline */
    textview_Layout,		/* supply a page layout plan */
    textview_NewPage,		/* page break */
    textview_Footnote,
    textview_Header,
    textview_TextTag,		/* an invisible anchor: lays out as nothing */
    textview_TextRef
};

struct textview_getstring {
    char *(*func)(void *rock, struct style **sty);
    void *rock;
};

/* Running headers and footers. The text printer asks for each of the three
   parts (0 left, 1 centre, 2 right) of a header or footer object through
   func; the expansion of $page is the single character
   textview_PAGENUMCHAR, which the printer replaces with each page's number. */
#define textview_PAGENUMCHAR '\001'
/* $chapter and $section expand to these characters, which the printer
   replaces with the text of the heading in force on the page: the
   top-level heading and the next level down, without their numbers. */
#define textview_CHAPTERCHAR '\002'
#define textview_SECTIONCHAR '\003'
struct textview_getheader {
    int isfooter;		/* 0: a running header, 1: a running footer */
    char *(*func)(void *rock, int pos, int *haspage);
				/* returns a malloc'd string, or NULL when the part is empty */
    void *rock;
};

struct textps_layout_plan;
struct textview_getlayout {
    struct textps_layout_plan *(*func)(void *rock, long pagew, long pageh);
    void *rock;
};

/* A note for the foot of the page (or the end of the document): the text
   object whose characters are the note, an optional title printed in bold
   ahead of it, and an optional plain string printed after the title when
   there is no text object. The printer copies the strings. */
struct textview_footnote {
    struct dataobject *text;
    char *title;
    char *body;
};

struct textview_insetdata {
    enum textview_insettype type;
    union {
	struct textview *StitchText;
	struct textview_getstring StitchString;
	struct textview_getlayout Layout;
	struct {
	    struct bpv *view;
	    int haspagenum;
	    long pagenum;
	} NewPage;
	struct textview_getheader Header;
	struct textview_footnote Footnote;
    } u;
};

/* Layout plans, all in points. A column is a vertical stack of bands. */
#define textview_coltag_NewPage 1	/* column starts a new physical page */
#define textview_coltag_FootNotes 2	/* footnotes may go here */
#define textview_coltag_PageBreak 4	/* a page break skips forward to such a column */

struct textps_layout_block {
    long x1, x2;
    long height;
};

struct textps_layout_column {
    short coltags;
    long x, y;			/* y is the top edge */
    long w, h;
    int numparts;
    struct textps_layout_block *parts;
};

struct textps_layout_plan {
    long planid;
    long numcols;
    struct textps_layout_column *cols;
    long repeat;		/* 0: end after the last column; N: repeat the last N forever */
};

#endif
