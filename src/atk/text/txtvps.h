#ifndef _txtvps_H
#define _txtvps_H
/* Internal structures of the text layout engine used for printing
   (txtvps.c). All sizes and positions are integers in units of
   RESOLUTION per point. */

#define textps_DefaultMargin (72)	/* points */

#define RESOLUTION 10

/* Headings (contents) and index terms found while the text is slurped.
   Each is tied to the style run it covers; linenum gets the layout line
   the run first appears on, and pagenum the page number printed there. */
#define locatag_Undef (-99999)
#define locatag_Content 1
#define locatag_Index 2
#define textps_NUMLEV 24
struct textps_locatag {
    int type;
    int level;			/* position of the style in the contents list, or 1/2 for index/indexi */
    int rank;			/* contents: 1 for the top level used in the document */
    struct textps_locatag *waiting;	/* the next tag waiting on the same word */
    char *name;
    char *numstr;		/* contents: the heading's number, "1.2" */
    long linenum;
    long pagenum;
    struct textps_locatag *next;
};
#define dRESOLUTION 10.0
#define NULLINT (-9999999)
#define ToPS(val) (((double)(val)) / dRESOLUTION)

/* special word types (the start field of a word) */
#define wordflag_Tab  (-1)
#define textps_FootnoteGap (18)	/* points between the text and the notes */
#define lineflag_Footnote (-1)	/* numwords of the rule line above the notes */

#define wordflag_View (-2)	/* an inset that draws itself through PrintDevRect */
#define wordflag_Spec (-3)	/* a textview_insetdata word; only page breaks so far */

struct textps_word {
    int start, len;		/* in the line's letters array, or wordflag_* */
    long xpos;
    long width;			/* not including spaces */
    int run;
    int placeholder;		/* an inset that cannot be printed */
    struct textps_locatag *tag;	/* headings and index terms that belong to this word */
    struct view *v;		/* wordflag_View words */
    long deswidth;		/* logical width given to the view */
    long vheight;		/* its height */
    long voff;			/* part of it above the baseline */
    long viewskip;		/* part of the height already shown on earlier pages */
    long visheight;		/* height of the part of the view this line shows */
    struct textview_insetdata inset;
};

struct textps_tmp_word {
    int start, len;
    int run;
    struct textps_style *style;
    long width;			/* including spaces */
    long spaces;
    long blank;			/* spaces of a blank word dropped at a line start, kept to put back */
    long tmppos, tmptabnum;
    int breakable;		/* 0 no, 1 may, 2 end of line, 3 end of column, 4 end of page, 5 end of file */
    long footnotenumber;	/* footnote words */
    int placeholder;
    struct textps_locatag *tag;
    struct view *v;		/* wordflag_View words */
    long deswidth, desheight, askw;	/* size the view asked for, and the width it was asked at */
    long phoff;			/* placeholders: the part of the box above the baseline */
    long classw;		/* the line width flexible was found for */
    int flexible;		/* the view takes all the width it is offered */
    struct textview_insetdata inset;
};

struct textps_line {
    long colnum;
    int lineheight;
    int baseline;		/* distance from the top of the line */
    long clipline;		/* >= 0: clip to this height from the top of the line */
    int firstword;
    int numwords;
    char *letters;
    struct textps_word *words;
};

struct textps_stylerun;
struct textps_srunlist {
    struct textps_stylerun *r;
    int num, size;
};

struct textps_layout {
    int numlines;
    int lines_size;
    struct textps_srunlist runs;
    struct textps_line **lines;
    struct textps_locatag *tags;	/* a top-level layout's headings and index terms */
    struct textview **owned;	/* temporary textviews whose inset views the lines use */
    int numowned, ownedsize;
};

struct textps_tabentry {
    long pos;
    enum style_TabAlignment kind;
};
struct textps_tablist {
    int refcount;
    int listsize;
    struct textps_tabentry *list;
};

#define textps_style_instack 1
#define textps_style_inline 2
#define textps_style_inlinestart 4
#define textps_pushtype_None 0
#define textps_pushtype_Env 1
#define textps_pushtype_Style 2
#define textps_pushtype_View 3

struct textps_style {
    int pushtype;
    struct environment *env;	/* NULL: ends after the lexer's text */
    long endpos;
    long runnum;

    struct printfont *font;
    int fontsize;
    int realfontsize;		/* not coerced to be positive */
    char *fontfamily;
    long leftmargin, rightmargin, paraindent;
    long baselineoffset, linespacing, paraspacing;
    enum style_Justification justification;
    long fontfaces, miscflags;
    struct textps_tablist *tabs;
    char *tabfill;
    boolean hascolor;
    double cr, cg, cb;

    struct textps_style *next;	/* for the heap list */
    int lexlevel;
    short usage;
};

#define MAXTABFILLLEN 8
struct textps_stylerun {
    struct printfont *font;
    int fontsize;
    long baselineoffset;	/* from the line's baseline; + is down */
    long miscflags;
    char tabfill[MAXTABFILLLEN + 1];
    long tabfillwidth;
    boolean hascolor;
    double cr, cg, cb;
};

#define textps_lexer_Text 1
#define textps_lexer_CharArray 2

struct textps_lexstate_text {
    int type;
    long len, pos;
    long nextenvpos;
    struct text *txt;
    struct textview *txtv;
    char *str;			/* char-array lexers */
    struct style *sty;
};

struct textps_layout_history_unit {
    struct textps_layout_plan *plan;
    long coltyp, colnum;
};

struct textps_layout_history {
    long pagew, pageh;
    struct textps_layout_column **cols;	/* columns used so far, in order */
    long numcols;
    long cols_size;
    struct textps_layout_history_unit *plans;	/* stack of plans in use */
    long numplans;
    long plans_size;
};

struct textps_slurp {
    struct textps_tmp_word *tmpwords;
    int tmpwords_size, numwords;
    int wordseaten;
    unsigned char *tmpletters;
    long tmpletters_size;
    long letters_pt;
    struct textps_style *curstyle;
    struct textps_style **stylestack;
    int stylestack_num, stylestack_size;
    struct textps_style *styleheap;
    struct textps_srunlist runs;

    struct textps_lexstate_text *lexers;
    int lexernum, lexers_size;

    long skipped;		/* insets that could not be printed */
    int footnotenumber;		/* notes counted so far */
    struct text *marktext;	/* the text holding the last footnote mark, */
    long markend;		/* and the position just after it */
    boolean notesok;		/* footnote space exists: a top-level text */
    struct textps_layout_history *history;

    boolean contents;		/* collect headings and index terms: the main text of a document */
    boolean enumerate;		/* number the headings in the printed text */
    struct textps_locatag *tags, **tagtail;
    struct textps_locatag *pend;	/* headings seen, waiting for the next word to belong to */
    long lastline;		/* index of the last line laid out, or -1 */
    int rankof[textps_NUMLEV];	/* rank of each contents level among the levels in use */
    long counters[textps_NUMLEV + 3];
    int lastlev, curlev;
    char *pendingnum;		/* number to show at the start of the heading just entered */
};

/* Notes that were open on screen when printing began, and the texts that
   had notes closed, so that both can be put back. */
struct textps_openrec {
    struct dataobject *note;
    struct text *owner;
};
struct textps_ownerrec {
    struct text *owner;
    long modified;
};
struct textps_openlist {
    struct textps_openrec *open;
    int numopen, openalloc;
    struct textps_ownerrec *owners;
    int numowners, owneralloc;
};

/* the notes of a text, laid out as they are met */
struct textps_simple_layout_state {
    struct textps_slurp *slurp;
    struct textps_layout *footnotes;
    struct textview **owned;	/* temporary textviews on the note bodies */
    int numowned, ownedsize;
    struct textps_openlist reopen;
};

#endif
