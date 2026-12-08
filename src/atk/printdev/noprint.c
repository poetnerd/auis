/* noprint.c -- data object for the noprint test inset.
   It must never gain print methods; see noprint.ch. */

#include <andrewos.h>
#include <string.h>
#include <stdlib.h>
#include <dataobj.ih>
#include <noprint.eh>

#define DEFAULTLABEL "noprint test inset"
#define MAXFILELINE 255

void noprint__SetLabel(struct noprint *self, char *s)
{
    if (self->label != NULL) free(self->label);
    self->label = strdup((s != NULL && *s != '\0') ? s : DEFAULTLABEL);
    noprint_SetModified(self);
    noprint_NotifyObservers(self, noprint_DATACHANGED);
}

boolean noprint__InitializeObject(struct classhdr *ClassID, struct noprint *self)
{
    self->label = strdup(DEFAULTLABEL);
    return TRUE;
}

void noprint__FinalizeObject(struct classhdr *ClassID, struct noprint *self)
{
    if (self->label != NULL) free(self->label);
}

long noprint__Read(struct noprint *self, FILE *file, long id)
{
    long result = dataobject_NOREADERROR;
    char s[MAXFILELINE + 2];
    char label[MAXFILELINE + 2];
    long sid, eid;
    long len;
    boolean done = FALSE;

    label[0] = '\0';
    if (id == 0) {
	if (fscanf(file, "\\begindata{noprint,%ld", &sid) != 1
		|| getc(file) != '}' || getc(file) != '\n')
	    return dataobject_NOTBE2DATASTREAM;
    } else {
	int c;
	sid = id;
	if ((c = getc(file)) != '\n') ungetc(c, file);
    }
    while (!done) {
	char *nl;
	if (fgets(s, MAXFILELINE + 2, file) == NULL) {
	    result = dataobject_PREMATUREEOF;
	    break;
	}
	nl = s + strlen(s) - 1;
	if (*nl == '\n') *nl = '\0';
	if (s[0] == '\\') {
	    len = strlen("\\enddata{noprint,");
	    if (strncmp(s, "\\enddata{noprint,", len) != 0
		    || sscanf(s + len, "%ld}", &eid) != 1 || eid != sid)
		result = dataobject_MISSINGENDDATAMARKER;
	    done = TRUE;
	} else if (label[0] == '\0') {
	    strncpy(label, s, MAXFILELINE);
	    label[MAXFILELINE] = '\0';
	}
    }
    noprint_SetLabel(self, label);
    return result;
}

long noprint__Write(struct noprint *self, FILE *file, long writeID, int level)
{
    long id = noprint_GetID(self);

    if (self->header.dataobject.writeID != writeID) {
	self->header.dataobject.writeID = writeID;
	fprintf(file, "\\begindata{%s,%ld}\n", class_GetTypeName(self), id);
	if (self->label != NULL && strcmp(self->label, DEFAULTLABEL) != 0)
	    fprintf(file, "%s\n", self->label);
	fprintf(file, "\\enddata{%s,%ld}\n", class_GetTypeName(self), id);
    }
    return id;
}
