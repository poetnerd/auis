/* ********************************************************************** *\
 *         Copyright IBM Corporation 1988,1991 - All Rights Reserved      *
 *        For full copyright information see:'andrew/config/COPYRITE'     *
\* ********************************************************************** */
/* $Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/text/RCS/bp.c,v 1.4 1993/10/26 22:43:58 gk5g Exp $ */
/* $ACIS:$ */
/* $Source: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/text/RCS/bp.c,v $ */

#ifndef lint
static char *rcsid = "$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/text/RCS/bp.c,v 1.4 1993/10/26 22:43:58 gk5g Exp $";
#endif /* lint */

#include <andrewos.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <class.h>
#include <bp.eh>

char * bp__ViewName(struct bp *self)
{
    return "bpv";
}

boolean bp__InitializeObject(struct classheader *classID, struct bp *self)
{
    self->haspagenum = FALSE;
    self->pagenum = 0;
    return TRUE;
}

void bp__SetPageNum(struct bp *self, long newval)
{
    self->haspagenum = TRUE;
    self->pagenum = newval;
    bp_SetModified(self);
}

void bp__ClearPageNum(struct bp *self)
{
    self->haspagenum = FALSE;
    bp_SetModified(self);
}

/* A break with a page number has a body: "Version 2", then "y <number>"
   (the "n" form is read but never written), then the end of the data.
   A break without one has no body at all, which is also the old format,
   so everything written before page numbers existed reads unchanged. */
long bp__Read(struct bp *self, FILE *file, long id)
{
    char buf[200], name[200], *end;
    int c;
    long val;

    c = getc(file);
    if (c == EOF)
	return dataobject_PREMATUREEOF;
    ungetc(c, file);
    self->haspagenum = FALSE;
    self->pagenum = 0;
    if (c != 'V')
	return super_Read(self, file, id);

    bp_SetID(self, bp_UniqueID(self));
    if (!fgets(buf, sizeof(buf), file))
	return dataobject_PREMATUREEOF;
    if (strncmp(buf, "Version 2", 9) != 0)
	return dataobject_BADFORMAT;
    if (!fgets(buf, sizeof(buf), file))
	return dataobject_PREMATUREEOF;
    if ((buf[0] != 'y' && buf[0] != 'n') || buf[1] != ' ')
	return dataobject_BADFORMAT;
    val = strtol(buf + 2, &end, 10);
    if (end == buf + 2)
	return dataobject_BADFORMAT;
    self->haspagenum = (buf[0] == 'y');
    self->pagenum = val;
    if (!fgets(buf, sizeof(buf), file))
	return dataobject_PREMATUREEOF;
    if (strncmp(buf, "\\enddata{", 9) != 0)
	return dataobject_BADFORMAT;
    {
	char *comma = strchr(buf + 9, ',');
	size_t n;

	if (comma == NULL)
	    return dataobject_BADFORMAT;
	n = (size_t) (comma - (buf + 9));
	if (n >= sizeof(name))
	    return dataobject_BADFORMAT;
	memcpy(name, buf + 9, n);
	name[n] = '\0';
	val = strtol(comma + 1, &end, 10);
	if (val != id || strcmp(name, class_GetTypeName(self)) != 0)
	    return dataobject_BADFORMAT;
    }
    return dataobject_NOREADERROR;
}

long bp__Write(struct bp *self, FILE *file, long writeID, int level)
{
    if (!self->haspagenum)
	return super_Write(self, file, writeID, level);
    if (bp_GetWriteID(self) != writeID) {
	bp_SetWriteID(self, writeID);
	fprintf(file, "\\begindata{%s,%ld}\n", class_GetTypeName(self), bp_GetID(self));
	fprintf(file, "Version 2\ny %ld\n", self->pagenum);
	fprintf(file, "\\enddata{%s,%ld}\n", class_GetTypeName(self), bp_GetID(self));
    }
    return bp_GetID(self);
}
