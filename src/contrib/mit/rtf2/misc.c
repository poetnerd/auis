/*  
 misc.c of

 Rtf2: A facility to convert RTF files to files 
 compatible with the ATK file format.

 Rtf2 is copyright (c) 1991 by the Massachusetts Institute of
 Technology.

 RTF is a product of the Microsoft Corporation.

 Permission to use, copy, modify, and distribute this software and
 its documentation for any purpose and without fee is hereby granted,
 provided that the above copyright notice and the name of the author(s)
 appear in all copies; that both that copyright notice, the name of
 the author(s) and this permission notice appear in supporting
 documentation; and that the name of the Massachusetts Institute of
 Technology not be used in advertising or publicity pertaining to
 distribution of the software without specific, written prior
 permission.  The Massachusetts Institute of Technology makes no
 representations about the suitability of this software for any purpose.
 It is provided "as is" without express or implied warranty.
 
 Rtf2 was written by Jeremy Paul Kirby, jpkirby@ATHENA.MIT.EDU and Scott Rixner, rixner@ATHENA.MIT.EDU

 $Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/contrib/mit/rtf2/RCS/misc.c,v 1.1 1994/02/02 19:03:25 susan Exp $
*/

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
 *  $Disclaimer: This software is part of version 5.2.0 of the 
 * Andrew User Interface System and is the 
 * property of IBM, Carnegie Mellon University, 
 * and the other copyright holders.  The source 
 * code of this version is for the sole use of 
 * members of the Andrew Consortium with 
 * memberships extending into calendar year 
 * 1993.  This source code is not to be distributed 
 * to non-members of the consortium nor beyond 
 * a fifty-mile radius from the membership address.  
 * Binary object code compiled or derived from 
 * these sources is not to be distributed to non-
 * members.  Members may have additional 
 * distribution rights granted by prior written 
 * permission of Carnegie Mellon University.
 * 
 * IBM, CARNEGIE MELLON UNIVERSITY, 
 * AND THE OTHER COPYRIGHT HOLDERS
 *  DISCLAIM ALL WARRANTIES WITH 
 * REGARD TO THIS SOFTWARE, INCLUDING 
 * ALL IMPLIED WARRANTIES OF MERCHANT-
 * ABILITY AND FITNESS. IN 
 * NO EVENT SHALL  IBM, CARNEGIE 
 * MELLON UNIVERSITY, OR ANY OTHER 
 * COPYRIGHT HOLDER BE LIABLE FOR 
 * ANY SPECIAL, INDIRECT OR CONSE-
 * QUENTIAL DAMAGES OR ANY DAMAGES 
 * WHATSOEVER RESULTING FROM LOSS OF
 * USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR
 * OTHER TORTIOUS ACTION, ARISING OUT 
 * OF OR IN CONNECTION WITH THE USE OR
 * PERFORMANCE OF THIS SOFTWARE.
 *  $
 *  $
*/

#ifndef NORCSID
#define NORCSID
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/contrib/mit/rtf2/RCS/misc.c,v 1.1 1994/02/02 19:03:25 susan Exp $";
#endif


#include <stdio.h>
#include <ctype.h>
#include <unistd.h>
#include "rtf2.h"
#include "input.h"

extern TABLE Table;
extern FILESTACK FileStack;
extern char *Fileout;

char * makelower(char *instruction)
{
  int i;
  
  for(i=0; i<strlen(instruction); i++)
    {
      if(isupper(instruction[i]))
	instruction[i] = tolower(instruction[i]);
    }

  return(instruction);
}
  
/* For Development Use Only:  Comment Out for Final Production */
void TempPrintList()
{
  TABLE tmp=Table;

  while(tmp != NULL)
    {
      printf("rtfword is %s  mode is %d ez is ", tmp->rtfword, tmp->mode);
      if(tmp->mode & COMMAND)
	printf("COMMAND\n");
      else 
	printf("%s\n", tmp->ez.word);
      tmp = tmp-> next;
    }
}


int offset(char *string, char character)
{
  char *loc;

  loc = index(string, character);

  if (loc) return (strlen(string) - strlen(loc));
  else return(strlen(string));
}


int roffset(char *string, char character)
{
  char *loc;

  loc = rindex(string, character);

  if (loc) return (strlen(string) - strlen(loc));
  else return(strlen(string));
}


void usage()
{
  fprintf(stderr, "\nUsage:  %s %s\n\n", me,
	 "[rtffile [ezfile]] [-t transtable] [-e stderrfile]");
  exit(1);
}


/* Copy a file name into a buffer of TMP_SIZE bytes.  A name that does not
 * fit ends the program with a message instead of overflowing the buffer. */
void CopyName(char *dest, char *src)
{
  if(strlen(src) >= TMP_SIZE)
    {
      fprintf(stderr, "* Error!\n* %s: File name too long (%d characters, the limit is %d): %.40s...\n",
	      me, (int) strlen(src), TMP_SIZE - 1, src);
      exit(1);
    }
  strcpy(dest, src);
}


/* Move a file to a new name without a shell.  rename(2) is used; only when
 * the two names are on different file systems is the file copied and the old
 * name removed.  Returns 0 on success. */
int MoveFile(char *from, char *to)
{
  FILE *in, *out;
  char buf[4096];
  size_t n;
  int bad = 0;

  if(rename(from, to) == 0)
    return(0);
  if(errno != EXDEV)
    return(-1);

  in = fopen(from, "r");
  if(in == NULL)
    return(-1);
  out = fopen(to, "w");
  if(out == NULL)
    {
      fclose(in);
      return(-1);
    }
  while((n = fread(buf, 1, sizeof(buf), in)) > 0)
    if(fwrite(buf, 1, n, out) != n)
      {
	bad = 1;
	break;
      }
  if(ferror(in))
    bad = 1;
  fclose(in);
  if(fclose(out) != 0)
    bad = 1;
  if(bad)
    {
      unlink(to);
      return(-1);
    }
  return(unlink(from));
}


/* The RTF input is not always grouped the way the translation expects (for
 * instance, writers that switch attributes on and off instead of grouping
 * them), so the output can end up with unmatched braces.  A stray brace would
 * make ez misread the rest of the document, so the file is repaired: unmatched
 * closing braces are dropped and missing ones are supplied before the final
 * \enddata line. */
static void RebalanceFile(char *path)
{
  FILE *fp;
  char *buf, *out, *trailer;
  long size, i, n = 0;
  int depth = 0;

  fp = fopen(path, "r");
  if(fp == NULL)
    return;
  fseek(fp, 0L, SEEK_END);
  size = ftell(fp);
  rewind(fp);
  buf = (char *) malloc(size + 1);
  out = (char *) malloc(size + 1);
  if(buf == NULL || out == NULL || fread(buf, 1, size, fp) != (size_t) size)
    {
      fclose(fp);
      return;
    }
  fclose(fp);
  buf[size] = '\0';

  trailer = NULL;
  for(i = 0; i < size; i++)
    if(buf[i] == '\n' && !strncmp(buf + i, "\n\\enddata{text, ", 16))
      trailer = buf + i;
  if(trailer == NULL)
    return;
  size = trailer - buf;

  for(i = 0; i < size; i++)
    {
      if(buf[i] == '\\' && i + 1 < size)
	{
	  out[n++] = buf[i++];
	  out[n++] = buf[i];
	}
      else if(buf[i] == '{')
	{
	  depth++;
	  out[n++] = buf[i];
	}
      else if(buf[i] == '}')
	{
	  if(depth > 0)
	    {
	      depth--;
	      out[n++] = buf[i];
	    }
	}
      else
	out[n++] = buf[i];
    }

  fp = fopen(path, "w");
  if(fp == NULL)
    return;
  fwrite(out, 1, n, fp);
  for(; depth > 0; depth--)
    fputc('}', fp);
  fputs(trailer, fp);
  fclose(fp);
}

void CloseFiles()
{
  fprintf(fout, "\n\\enddata{text, %d}\n", MasterToken);

  fclose(fout);
  if(Fileout != NULL)
    RebalanceFile(Fileout);
  fclose(ftrans);
  if(ferr != NULL)
    fclose(ferr);
}


void AbsorbSpace()
{
  int in;
  char ch;

  while((in = fgetc(fin)) != EOF)
    {
      ch = (char) in;
      if(ch != ' ' && ch != '\t')
	{
	  ungetc(ch, fin);
	  break;
	}
    }
}


void AbsorbNewlines()
{
  int in;
  char ch;

  while((in = fgetc(fin)) != EOF)
    {
      ch = (char) in;
      if(ch != '\n' && ch != '\r')
	{
	  ungetc(ch, fin);
	  break;
	}
      else
	CurrLine++;
    }
}


void AbsorbWhiteSpace()
{
  int in;
  char ch;

  while((in=fgetc(fin)) != EOF)
    {
      ch = (char) in;
      if (ch=='\n' || ch=='\r')
	CurrLine++;
      else if(ch != ' ' && ch!='\t')
	{
	  ungetc(ch, fin);
	  break;
	}
    }
}

int reverse(char s[])
{
    int c, i, j;
    for(i=0, j=strlen(s)-1; i<j; i++, j--)
    {
	c=s[i];
	s[i]=s[j];
	s[j]=c;
    }
    return 0;
}

int itoa(int n, char s[])
{
    int i, sign;
    if ((sign=n) < 0)
	n = -n;
    i=0;
    do{
	s[i++] = n % 10 + '0';
    } while ((n /=10)>0);
    if(sign<0)
	s[i++] = '-';
    s[i] = '\0';
    reverse(s);
    return 0;
}

/* The names of the ez styles open in the output, outermost first; Levels of
 * them are in use.  The names are not copied, so they must stay valid. */
static char **OpenNames = NULL;
static int MaxNames = 0;

/*
 *
 *  Write the start of an ez style and remember that it is open.
 *
 */
void OpenStyle(char *name)
{
   if(Levels >= MaxNames)
   {
      MaxNames = MaxNames ? MaxNames * 2 : 16;
      OpenNames = (char **) realloc(OpenNames, MaxNames * sizeof(char *));
      if(OpenNames == NULL)
      {
	 fprintf(stderr, "%s: out of memory\n", me);
	 exit(1);
      }
   }
   fprintf(fout, "\\%s{", name);
   OpenNames[Levels++] = name;
}

/*
 *
 *  Close open styles, innermost first, until LEVEL of them are left.
 *
 */
void CloseTo(int level)
{
   for(; Levels>level; Levels--)
      fputc('}', fout);
}

void CloseBraces()
{
   CloseTo(0);
   FontSize = 24;
}

/*
 *
 *  Turn off one open style, as RTF's \b0 or \i0 does: the styles opened
 *  after it are closed, it is closed, and they are opened again, so the
 *  output stays balanced and the others stay on.  Nothing happens when
 *  the style is not open.
 *
 */
void CloseStyle(char *name)
{
   int i, k, n;
   char **above;

   for(i = Levels - 1; i >= 0; i--)
      if(!strcmp(OpenNames[i], name))
	 break;
   if(i < 0)
      return;

   n = Levels - i - 1;
   above = (char **) malloc((n + 1) * sizeof(char *));
   if(above == NULL)
   {
      fprintf(stderr, "%s: out of memory\n", me);
      exit(1);
   }
   for(k = 0; k < n; k++)
      above[k] = OpenNames[i + 1 + k];

   CloseTo(i);
   for(k = 0; k < n; k++)
      OpenStyle(above[k]);
   free(above);
}

/*
 *
 *  RTF groups save the character formatting when they open and restore it
 *  when they close.  SaveStyles copies the names of the open styles and
 *  the font size into S, for RestoreStyles.
 *
 */
void SaveStyles(STYLESAVE *s)
{
   int i;

   s->names = (char **) malloc((Levels + 1) * sizeof(char *));
   if(s->names == NULL)
   {
      fprintf(stderr, "%s: out of memory\n", me);
      exit(1);
   }
   for(i = 0; i < Levels; i++)
      s->names[i] = OpenNames[i];
   s->n = Levels;
   s->fontsize = FontSize;
}

/*
 *
 *  Make the open styles the ones SaveStyles recorded: close back to the
 *  last style the two have in common, then open the recorded ones that
 *  are missing, as when a \plain or \b0 inside the group turned off a
 *  style of the enclosing group.  Frees the copy in S.
 *
 */
void RestoreStyles(STYLESAVE *s)
{
   int i;

   for(i = 0; i < s->n && i < Levels; i++)
      if(strcmp(s->names[i], OpenNames[i]))
	 break;
   CloseTo(i);
   for(; i < s->n; i++)
      OpenStyle(s->names[i]);
   FontSize = s->fontsize;
   free(s->names);
}

/*
 *
 *  Return 1 the first time NAME is seen, 0 after: an unknown
 *  command is reported once, not at every use.
 *
 */
int FirstWarning(char *name)
{
   static char *seen[256];
   static int nseen = 0;
   int i;

   for(i = 0; i < nseen; i++)
      if(!strcmp(seen[i], name))
         return 0;
   if(nseen < 256 && (seen[nseen] = malloc(strlen(name) + 1)) != NULL)
      strcpy(seen[nseen++], name);
   return 1;
}
