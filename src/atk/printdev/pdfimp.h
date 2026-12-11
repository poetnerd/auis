/* pdfimp: renders a PostScript program with Ghostscript and reads back
   the one page it makes, so pdfdev can import it as a form XObject;
   psdev uses the same run to check a program before copying it in. */

struct pdfimp;

/* Ghostscript renders code onto a page bbox[2]-bbox[0] by
   bbox[3]-bbox[1] points with bbox[0..1] at its origin, showpage
   ignored. Returns the PDF (malloc'd, *outlen bytes), or NULL if gs is
   missing (*nogs set non-zero), fails or times out. */
unsigned char *pdfimp_Render(const char *code, long len, const double *bbox, size_t *outlen, int *nogs);

/* Runs the program the same way, with no output, to see whether it
   works: 1 if it ran without error, 0 if not, -1 if there is no gs. */
int pdfimp_Check(const char *code, long len, const double *bbox);

/* Reads the first page of a PDF (uncompressed xref table, no object
   streams) and everything its resources reference. NULL on anything
   unexpected; nothing is written until it has all been read. */
struct pdfimp *pdfimp_Parse(const unsigned char *pdf, size_t len);

/* The object writer pdfimp_Write uses: alloc returns a new object
   number, begin starts object n, put writes bytes. */
struct pdfimp_out {
    long (*alloc)(void *rock);
    void (*begin)(void *rock, long n);
    void (*put)(void *rock, const void *data, size_t len);
    void *rock;
};

/* Writes the page as a form XObject whose BBox is 0 0 bw bh, followed
   by the objects it needs; returns the form's object number. */
long pdfimp_Write(struct pdfimp *imp, struct pdfimp_out *out, double bw, double bh);

void pdfimp_Free(struct pdfimp *imp);
