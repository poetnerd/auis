/*  
 2RFunctions.c of

 2rtf: a facility to convert files in the ATK file format to
 RTF manuscript files.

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

 2rtf was written by Scott Rixner, rixner@ATHENA.MIT.EDU and Jeremy Paul Kirby, jpkirby@ATHENA.MIT.EDU

 $Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/contrib/mit/2rtf/RCS/2RFunctions.c,v 1.1 1994/02/02 19:05:24 susan Exp $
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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/contrib/mit/2rtf/RCS/2RFunctions.c,v 1.1 1994/02/02 19:05:24 susan Exp $";
#endif


#include <stdio.h>
#include <sys/file.h>
#include <ctype.h>
#include "2rtf.h"
#include "input.h"

int RStyleConvert(char *p1, char *p2, char *p3, char *p4, struct StyleStackStruct *tmp);
int RSLMargin(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSRMargin(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSTMargin(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSBMargin(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSIndent(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSIpSpacing(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSAbove(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSBelow(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSIlSpacing(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSFontFamily(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSFontSize(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSFontScript(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSTabChange(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSFontFace(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int RSJustify(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp);
int Delimeter(char *units, char *n);
int RNOP(char *command, int transform, int tofind);
int RDelete(char *command, int transform, int tofind);
int RError(char *command, int transform, int tofind);
int RBegin(char *command, int transform, int tofind);
int RDSVer(char *command, int transform, int tofind);
int REnd(char *command, int transform, int tofind);
int RText(char *command, int transform, int tofind);
int RAnnotation(char *command, int transform, int tofind);
int RFootnote(char *command, int transform, int tofind);
int RSkip(char *command, int transform, int tofind);
int RTitle(char *command, int transform, int tofind);
int RNewpage(char *command, int transform, int tofind);
int RTable(char *command, int transform, int tofind);
int RHeader(char *command, int transform, int tofind);
int RSize(char *command, int transform, int tofind);
int RFont(char *command, int transform, int tofind);
int RTemplate(char *command, int transform, int tofind);
int RIndent(char *command, int transform, int tofind);
int RIndex(char *command, int transform, int tofind);
int RStyleMain(char *command, int transform, int tofind);
int RScript(char *command, int transform, int tofind);
int RLeft(char *command, int transform, int tofind);
int RMajorHeading(char *command, int transform, int tofind);
int RHeading(char *command, int transform, int tofind);
int RSubHeading(char *command, int transform, int tofind);
int RChapter(char *command, int transform, int tofind);
int RSection(char *command, int transform, int tofind);
int RSubSection(char *command, int transform, int tofind);
int RParagraph(char *command, int transform, int tofind);
int RCaption(char *command, int transform, int tofind);
int RQuotation(char *command, int transform, int tofind);
int RDescription(char *command, int transform, int tofind);
int RExample(char *command, int transform, int tofind);
int RDisplay(char *command, int transform, int tofind);
int RVerbatim(char *command, int transform, int tofind);


/*
 *
 *  Function that returns a pointer to the function
 *  associated with RTFWORD.
 *
 */
FP AssignFunc(char *rtfword)
{
  static struct func_words fnlist[FUNCTION_SIZE] = {
      {"begin",		    RBegin},
      {"caption",	    RCaption},
      {"chapter",	    RChapter},
      {"delete",	    RDelete},
      {"description",	    RDescription},
      {"display",	    RDisplay},
      {"dsver",		    RDSVer},
      {"end",		    REnd},
      {"example",	    RExample},
      {"font",		    RFont},
      {"heading",	    RHeading},
      {"indent",	    RIndent},
      {"index",		    RIndex},
      {"left",		    RLeft},
      {"majorheading",	    RMajorHeading},
      {"nop",		    RNOP},
      {"paragraph",	    RParagraph},
      {"quotation",	    RQuotation},
      {"script",	    RScript},
      {"section",	    RSection},
      {"size",		    RSize},
      {"skip",		    RSkip},
      {"style",		    RStyleMain},
      {"subheading",	    RSubHeading},
      {"subsection",	    RSubSection},
      {"template",	    RTemplate},
      {"title",		    RTitle},
      {"verbatim",	    RVerbatim}
  };
  int i;

  for(i = 0; i < FUNCTION_SIZE; i++)
     if(!ULstrcmp(rtfword, fnlist[i].word))
       return(fnlist[i].fname);

  return(RNOP);
}

/*
 *
 *  Function that parses all of the text associated with COMMAND
 *  without processing it or writing it to the output file.
 *
 */
int RDelete(char *command, int transform, int tofind)
{
   ParseText(tofind, NORMAL, NOP);
   return CONTINUE;
}

  
/*
 *
 *  NOP function.
 *
 */
int RNOP(char *command, int transform, int tofind)
{
    return CONTINUE;
}

/*
 *
 *  Notification of errors.
 *
 */
int RError(char *command, int transform, int tofind)
{
  fprintf(ferr, "* Unknown error!\n* %s: unknown error in input file.\n", me);
}

/*
 *
 *  The words a placeholder uses for an object of data stream type TYPE:
 *  a sentence naming the type, with a friendly name for the common ones.
 *
 */
static char *InsetName(char *type)
{
   static char generic[TMP_SIZE + 8];
   static struct { char *type; char *name; } names[] = {
      {"table", "table"},
      {"eq", "equation"},
      {"raster", "raster image"},
      {"image", "image"},
      {"zip", "drawing"},
      {"figure", "drawing"},
      {"fad", "animation"},
      {"chart", "chart"},
      {"music", "music"},
      {"layout", "layout"},
      {NULL, NULL}
   };
   static char sentence[2 * TMP_SIZE + 64];
   char *friendly = NULL;
   int i;

   for(i = 0; names[i].type != NULL; i++)
      if(!ULstrcmp(type, names[i].type))
         friendly = names[i].name;

   /* the type goes into RTF text: keep it to plain characters */
   sprintf(generic, "%.*s", TMP_SIZE - 1, type);
   for(i = 0; generic[i] != '\0'; i++)
      if(!isalnum((unsigned char) generic[i]) && generic[i] != ' ' && generic[i] != '_')
         generic[i] = '?';

   /* Say what was there, for a reader who has never seen an inset. */
   if(friendly != NULL && ULstrcmp(friendly, generic))
      sprintf(sentence, "An ATK inset of type %s (%s) has no RTF representation.",
              generic, friendly);
   else
      sprintf(sentence, "An ATK inset of type %s has no RTF representation.", generic);
   return(sentence);
}

/*
 *
 *  Pass over the data of an object whose \begindata has just been read,
 *  through its matching \enddata line, including any objects inside it.
 *
 */
static void SkipInset(void)
{
   int depth = 1;
   int in, n;
   char word[16];

   while(depth > 0 && (in = fgetc(fin)) != EOF)
   {
      if(in == '\n')
         CurrLine++;
      if(in != '\\')
         continue;

      in = fgetc(fin);
      if(in == EOF)
         break;
      if(in == '\n')
         CurrLine++;
      if(!isalpha(in))
         continue;

      n = 0;
      do
      {
         if(n < sizeof(word) - 1)
            word[n++] = (char) in;
         in = fgetc(fin);
      } while(in != EOF && isalpha(in));
      word[n] = '\0';
      if(in == EOF)
         break;
      ungetc(in, fin);

      if(in == '{' && !strcmp(word, "begindata"))
         depth++;
      else if(in == '{' && !strcmp(word, "enddata"))
         depth--;
   }

   /* the rest of the \enddata{type,id} line */
   while((in = fgetc(fin)) != EOF && in != '}')
      ;
}

/*
 *
 *  On encountering a \begindata in the ez document, set up
 *  an entry on the IdStack to keep track of the new recursion.
 *  Pass POP_JOB as tofind, which is an identifier that
 *  will be used by enddata to finish the recursion.
 *  Look up the data object to see if there is a function
 *  to handle it, if not, write a placeholder such as [table] in
 *  italic and skip the object's data.
 *
 */
int RBegin(char *command, int transform, int tofind)
{
   char type[TMP_SIZE];
   long int id = 0;
   struct IdStackStruct *tmp;
   int i;
   FP function = RNOP;
   static struct func_words typelist[TYPE_SIZE] = {
       {"text",			RText},
       {"note",			RAnnotation},
       {"fnote",		RFootnote},
       {"bp",			RNewpage},
       {"header",		RHeader},
       {"table",		RNOP/*RTable*/}
   };

   /* fscanf(fin, "%[^,],%ld}", type, &id); */
   input_read_up_to(type, TMP_SIZE, ',', fin);
   id = input_number(fin);
   input_match("}", fin);

   for(i = 0; i < TYPE_SIZE; i++)
      if(!ULstrcmp(type, typelist[i].word))
      {
         function = typelist[i].fname;
         break;
      }

   /* An object RTF has no place for: say what it was, and pass over its
    * data up to its own \enddata. */
   if(function == RNOP)
   {
      fprintf(fout, "{\\i [%s]}", InsetName(type));
      paragraph = 0;
      SkipInset();
      return CONTINUE;
   }

   tmp = (struct IdStackStruct *) malloc(sizeof(struct IdStackStruct));
   tmp->idnum = id;
   tmp->next = IdStack;
   IdStack = tmp;
   function(type, transform, POP_JOB);
   return CONTINUE;
}

/*
 *
 *  On encountering an \enddata in the ez document, check to
 *  see that the id number correctly matches the id number
 *  of the corresponding \begindata, if so pass POP_JOB back
 *  to ParseText() to let it know that the recursion is finished.
 *  This procedure will be called with transform set to
 *  HEADER four times for each headertext data object, and
 *  the first two times, a tab needs to be inserted to keep
 *  consistency with rtf headers.
 *
 */
int REnd(char *command, int transform, int tofind)
{
   char type[TMP_SIZE];
   long int id;
   static int headerflag = 0;

   if(transform == HEADER && !headerflag)
      headerflag = 4;

   /* fscanf(fin, "%[^,],%ld}", type, &id); */
   input_read_up_to(type, TMP_SIZE, ',', fin);
   id = input_number(fin);
   input_match("}", fin);

   if((IdStack != NULL) && (id == IdStack->idnum))
   {
      IdStack = IdStack->next;
      if(transform == HEADER)
         if(headerflag-- > 2)
            ungetc('\t', fin);
      return(POP_JOB);
   }
   else
   {
      printf("* Improper \\enddata encountered.  Id #: %ld", id);
   }
   return CONTINUE;
}

/*
 *
 *  Check for correct TextDSVersion.
 *
 */
int RDSVer(char *command, int transform, int tofind)
{
   int version;

   /* fscanf(fin, "%d}", &version); */
   version = input_number(fin);
   input_match("}", fin);
   if(version != TextDSVersion)
      fprintf(stderr, "* Error:\n* %s: Wrong TextDSVersion: %d.\n", me, version);
   return CONTINUE;
}

/*
 *
 *  Process text normally for a text data object.
 *
 */
int RText(char *command, int transform, int tofind)
{
   ParseText(tofind, transform, PRINTTOFILE);
   return CONTINUE;
}

/*
 *
 *  Process text for an annotation object by converting it
 *  into hidden text in rtf.
 *
 */
int RAnnotation(char *command, int transform, int tofind)
{
   int a, b, c;

   /* fscanf(fin, "%d %d %d", &a, &b, &c); */
   a = input_number(fin);
   input_skip_whitespace(fin);
   b = input_number(fin);
   input_skip_whitespace(fin);
   c = input_number(fin);

   fputs("{\\v ", fout);
   ParseText(tofind, NORMAL, PRINTTOFILE);
   fputs("}\n", fout);
   return CONTINUE;
}

/*
 *
 *  Process footnote data object.
 *
 */
int RFootnote(char *command, int transform, int tofind)
{
   fputs("{\\fs18\\up6 \\chftn {\\footnote \\pard\\plain\n", fout);
   fputs("\\s246 \\fs20 {\\fs18\\up6 \\chftn }", fout);
   ParseText(tofind, transform, PRINTTOFILE);
   fputs("}}\n", fout);
   return CONTINUE;
}

/*
 *
 *  Used for unknown commands, or commands that do nothing
 *  in rtf.  Processes the text associated with the command
 *  as if the command weren't there.
 *
 */
int RSkip(char *command, int transform, int tofind)
{
   ParseText(tofind, transform, PRINTTOFILE);
   return CONTINUE;
}

/*
 *
 *  Used for the title in an annotation.  This is scripted
 *  into "Author: nnnnnn.  " in rtf.
 *
 */
int RTitle(char *command, int transform, int tofind)
{
   fputs("Author: ", fout);
   ParseText(tofind, transform, PRINTTOFILE);
   fputs(".  ", fout);
   return CONTINUE;
}

/*
 *
 *  Handle page break data object.
 *
 */
int RNewpage(char *command, int transform, int tofind)
{
   fputs("\\page ", fout);
   ParseText(tofind, transform, PRINTTOFILE);
   return CONTINUE;
}

/*
 *
 *  Handle Headertext data objects - ParseText() with transform
 *  as HEADER, so that enddata knows to insert tabs, and the
 *  ez $ header commands are treated properly.  Styles 243 and
 *  244 are rtf's default footer and header styles.
 *
 */
int RHeader(char *command, int transform, int tofind)
{
   char type[TMP_SIZE], ch;
   int header = 0;
   int active;

   /* fscanf(fin, "\nwhere:%s\n", type); */
   input_skip_whitespace(fin);
   input_match("where:", fin);
   input_read_up_to_whitespace(type, TMP_SIZE, fin);
   input_skip_whitespace(fin);

   if(strcmp(type, "footer"))
      header = 1;

   /* fscanf(fin, "active:%d\n", &active); */
   input_match("active:", fin);
   active = input_number(fin);
   input_skip_whitespace(fin);

   CurrLine += 3;

   fprintf(fout, "{\\%s \\pard", header ? "header" : "footer");
   fprintf(fout, "\\plain \\s%d", header ? 244 : 243);
   fprintf(fout, "\\tqc\\tx4320\\tqr\\tx8640 ");
   ParseText(tofind, HEADER, PRINTTOFILE);
   fputs("}\n", fout);
   return CONTINUE;
}

/*
 *
 *  Handle processing tables.
 *
 */
int RTable(char *command, int transform, int tofind)
{
    return CONTINUE;
}

/*
 *
 *  Handle changes in font sizes.  Increase or decrease
 *  the fontsize, parse the text, then reset the fontsize
 *  to its value before the call.
 *
 */
int RSize(char *command, int transform, int tofind)
{
   long oldfont;

   oldfont = State.CurFontSize;

   if(strcmp(command, "smaller"))
       State.CurFontSize += 4;
   else
       State.CurFontSize -= 4;

   fprintf(fout, "{\\fs%ld ", State.CurFontSize);
   ParseText(tofind, transform, PRINTTOFILE);
   fputs("}", fout);

   State.CurFontSize = oldfont;
   return CONTINUE;
}

/*
 *
 *  Handle changes in script location.  Increase of decrease
 *  the script location, parse the text, then reset the
 *  script location to its value before the call.
 *
 */
int RScript(char *command, int transform, int tofind)
{
   int up = 0;
   long oldpos;

   oldpos = State.CurScriptMovement;

   if(strcmp(command, "subscript"))
       up = 1;
   if(up)
       State.CurScriptMovement += 6;
   else
       State.CurScriptMovement -= 6;

   fprintf(fout, "{\\%s%ld ", up ? "up" : "dn", State.CurScriptMovement);
   ParseText(tofind, transform, PRINTTOFILE);
   fputs("}", fout);

   State.CurScriptMovement = oldpos;
   return CONTINUE;
}

/*
 *
 *  Handle changes in fonts.  New York is the default
 *  font, and Chicago, Monaco, and Symbol were chosen
 *  for their universal availability on the Mac.
 *
 */
int RFont(char *command, int transform, int tofind)
{
   static struct FontStruct fonts[FONT_SIZE] = {
       {"sansserif",	CHICAGO},
       {"typewriter",	MONACO},
       {"symbol",	SYMBOL}
   };
   int i;
   int n = NEW_YORK;

   State.CurFontFamily = "andy";
   for(i=0; i<FONT_SIZE; i++)
      if(!strcmp(command, fonts[i].name))
      {
         n = fonts[i].num;
	 State.CurFontFamily = fonts[i].name;
         break;
      }

   fprintf(fout, "{\\f%d ", n);
   ParseText(tofind, transform, PRINTTOFILE);
   fprintf(fout, "}");

   return CONTINUE;
}

/*
 *
 *  Currently checks if the template is default.  If
 *  not, it prints an error and continues.  Ultimately
 *  it should send the template file through the style
 *  sheet interpreter.
 *
 */
int RTemplate(char *command, int transform, int tofind)
{
   char temp[TMP_SIZE];

   /* fscanf(fin, "%[^}]}", temp); */
   input_read_up_to(temp, TMP_SIZE, '}', fin);
   if(strcmp(temp, "default"))
       printf("Warning, template other than default: %s.\n", temp);
   fprintf(fout, "{\\*\\atktemplate %s}", temp);
   return CONTINUE;
}

/*
 *
 *  Handle changes in the left margin.
 *
 *  RTF imposes a paragraph boundry on indent styles.
 *  EZ's redisplay acts wrong when an indent occurs in
 *  the middle of a paragraph:  the left and right indent
 *  displayed conform to the indent in place at the
 *  beginning of the line.  Converting from EZ to RTF
 *  will cut a paragraph in two if an indent is discovered
 *  in the middle of a paragraph.  This is the right thing!
 *
 */
int RLeft(char *command, int transform, int tofind)
{
   long oldmar;
   char ch;

   oldmar = State.CurLeftIndentation;

   State.CurLeftIndentation += 720;
   if(!paragraph)
       fputs("\\par", fout);
   fprintf(fout, "\\li%ld ", State.CurLeftIndentation);
   ParseText(tofind, transform, PRINTTOFILE);

   ch = (char) fgetc(fin);
   if(ch == '\n' || ch == '\r')
   {
       CurrLine++;
       ch = (char) fgetc(fin);
       if(ch == '\n' || ch == '\r')
	   Newlines();
       else
	   ungetc(ch, fin);
   }
   else
       ungetc(ch, fin);
   fprintf(fout, "\\par\\li%ld ", oldmar);

   State.CurLeftIndentation = oldmar;
   return CONTINUE;
}

/*
 *
 *  Handle calls to indent by checking with the left
 *  and right indentations and changing them accordingly.
 *
 *  RTF imposes a paragraph boundry on indent styles.
 *  EZ's redisplay acts wrong when an indent occurs in
 *  the middle of a paragraph:  the left and right indent
 *  displayed conform to the indent in place at the
 *  beginning of the line.  Converting from EZ to RTF
 *  will cut a paragraph in two if an indent is discovered
 *  in the middle of a paragraph.  This is the right thing!
 *
 */
int RIndent(char *command, int transform, int tofind)
{
   long left, right;
   char ch;

   left = State.CurLeftIndentation;
   right = State.CurRightIndentation;

   State.CurLeftIndentation += 720;
   State.CurRightIndentation += 720;

   if(!paragraph)
      fputs("\\par", fout);
   fprintf(fout, "\\li%ld\\ri%ld ", State.CurLeftIndentation, State.CurRightIndentation);

   ParseText(tofind, transform, PRINTTOFILE);

   ch = (char) fgetc(fin);
   if(ch == '\n' || ch == '\r')
   {
       CurrLine++;
       ch = (char) fgetc(fin);
       if(ch == '\n' || ch == '\r')
	   Newlines();
       else
	   ungetc(ch, fin);
   }
   else
       ungetc(ch, fin);
   fprintf(fout, "\\par\\li%ld\\ri%ld ", left, right);

   State.CurLeftIndentation = left;
   State.CurRightIndentation = right;

   return CONTINUE;
}

/*
 *
 *  Handle visible and invisible index entries.  For
 *  invisible entries, the transform is set to INDEX
 *  so that "++" seperator gets properly parsed into
 *  "\:".
 *
 */
int RIndex(char *command, int transform, int tofind)
{
   fputs("{\\v {\\xe\\pard\\plain ", fout);
   if(!strcmp(command, "indexi"))
   {
      fputs("{\\v ", fout);
      ParseText(tofind, INDEX, PRINTTOFILE);
      fputs("}}}", fout);
   }
   else
   {
      ParseText(tofind, NORMAL, PRINTTOFILE);
      fputs("}}", fout);
   }
   return CONTINUE;
}

int StdStylesWritten = 0;
int BodyPending = 0;

/* The paragraph style and formatting (\sN and the rest) that a new
 * paragraph inside the style being written starts with; empty outside
 * a paragraph style. */
char ParaStart[TMP_SIZE] = "";

/*
 *
 *  The paragraph styles of ez's default template that have a style
 *  sheet entry of their own, under the ez name.  JUST is the RTF
 *  alignment word, BUMP the increase of the font size over the
 *  document's (0 for none), LI, RI and FI the indents, MONO a
 *  fixed-width font, OUTLINE the outline level (-1 for none) that
 *  puts the style in the navigators of Word and LibreOffice.  The
 *  style's number is TPL_STYLE_BASE plus its index.  The handlers
 *  (RChapter, ...) write the same formatting directly in each
 *  paragraph, as Word does.
 *
 *  The outline levels continue those of the headings (heading 1 is
 *  level 0, heading 2 level 1): chapter, section, subsection and
 *  paragraph are a document's own four-level hierarchy, and a
 *  document uses that or the two headings, not both.
 *
 */
struct TplStyle
{
   char *name;
   char *just;
   int bump, bold, italic, fi, li, ri, mono, outline;
};

static struct TplStyle TplStyles[] = {
   {"chapter",		"\\ql",	8, 1, 0, 0,    0,   0,   0, 0},
   {"section",		"\\ql",	4, 1, 0, 0,    0,   0,   0, 1},
   {"subsection",	"\\ql",	0, 1, 0, 0,    0,   0,   0, 2},
   {"paragraph",	"\\ql",	0, 0, 1, 0,    0,   0,   0, 3},
   {"caption",		"\\qc",	0, 1, 0, 0,    0,   0,   0, -1},
   {"quotation",	"",	0, 0, 1, 0,    720, 720, 0, -1},
   {"description",	"",	0, 0, 0, -720, 720, 0,   0, -1},
   {"example",		"\\ql",	0, 0, 0, 0,    720, 0,   1, -1},
   {"display",		"\\ql",	0, 0, 0, 0,    720, 720, 0, -1},
   {"verbatim",		"\\ql",	0, 0, 0, 0,    0,   0,   1, -1}
};
#define TPL_COUNT ((int) (sizeof(TplStyles) / sizeof(TplStyles[0])))

/* Bit I is set when the document uses TplStyles[I]; only those get a
 * style sheet entry, to keep the style list in Word short. */
static unsigned long TplUsed = 0;

/*
 *
 *  Write into BUF the paragraph formatting of TplStyles[I], the font
 *  size being SIZE plus the style's increase.
 *
 */
static void TplProps(int i, long size, char *buf)
{
   struct TplStyle *t = &TplStyles[i];

   sprintf(buf, "%s%s%s", t->just, t->bold ? "\\b" : "", t->italic ? "\\i" : "");
   if(t->bump)
      sprintf(buf + strlen(buf), "\\fs%ld", size + t->bump);
   if(t->fi)
      sprintf(buf + strlen(buf), "\\fi%d", t->fi);
   if(t->li)
      sprintf(buf + strlen(buf), "\\li%d", t->li);
   if(t->ri)
      sprintf(buf + strlen(buf), "\\ri%d", t->ri);
   if(t->mono)
      sprintf(buf + strlen(buf), "\\f%d", MONACO);
}

/*
 *
 *  Find out which of the template paragraph styles the input uses,
 *  by looking for \name in all of it, which also takes in the odd
 *  match inside text.  The style sheet comes before the text, so
 *  this has to be known first.  When the input cannot be read
 *  twice, all of them count as used.  The input is put back.
 *
 */
void ScanTemplateStyles(void)
{
   long pos = ftell(fin);
   char *buf = NULL, *p;
   size_t n = 0, cap = 0, got, len;
   int i;

   if(pos < 0)
   {
      TplUsed = ~0UL;
      return;
   }
   for(;;)
   {
      if(cap - n < 4096)
      {
	 cap = cap ? cap * 2 : 65536;
	 if((p = (char *) realloc(buf, cap)) == NULL)
	 {
	    free(buf);
	    fseek(fin, pos, SEEK_SET);
	    TplUsed = ~0UL;
	    return;
	 }
	 buf = p;
      }
      got = fread(buf + n, 1, cap - n - 1, fin);
      if(got == 0)
	 break;
      n += got;
   }
   buf[n] = '\0';
   fseek(fin, pos, SEEK_SET);

   for(p = buf; (p = (char *) memchr(p, '\\', n - (size_t) (p - buf))) != NULL; p++)
      for(i = 0; i < TPL_COUNT; i++)
      {
	 len = strlen(TplStyles[i].name);
	 if(!strncasecmp(p + 1, TplStyles[i].name, len)
	    && !isalnum((unsigned char) p[1 + len]))
	    TplUsed |= 1UL << i;
      }
   free(buf);
}

/*
 *
 *  Return the index of the template paragraph style (or heading
 *  style) called NAME, or -1.  Used to leave out the style sheet
 *  entry of a \define for a name the standard entries already
 *  cover.
 *
 */
static int TemplateName(char *name)
{
   static char *headings[] = {"majorheading", "heading", "subheading"};
   int i;

   for(i = 0; i < TPL_COUNT; i++)
      if(!ULstrcmp(name, TplStyles[i].name))
	 return i;
   for(i = 0; i < 3; i++)
      if(!ULstrcmp(name, headings[i]))
	 return TPL_COUNT + i;
   return -1;
}

/*
 *
 *  Write the style sheet entries every document gets: the header and
 *  footer styles, Normal, and the three that ez's majorheading,
 *  heading and subheading go by in Word's own names, Title, heading 1
 *  and heading 2.  The {\*\atkstyle} note in each keeps the ez name
 *  for rtf2.  The caller writes the \stylesheet group around them.
 *
 */
void StdStyleEntries(void)
{
   char props[TMP_SIZE];
   int i;

   StdStylesWritten = 1;
   fputs("{\\s243\\tqc\\tx4320\\tqr\\tx8640 \\sbasedon0\\snext243 footer;}", fout);
   fputs("{\\s244\\tqc\\tx4320\\tqr\\tx8640 \\sbasedon0\\snext244 header;}\n", fout);
   fputs("{\\s245 \\fs18\\up6 \\sbasedon0\\snext0 footnote reference;}", fout);
   fputs("{\\s246 \\fs20 \\sbasedon0\\snext246 footnote text;}\n", fout);
   fputs("{\\sbasedon222\\snext0 Normal;}", fout);
   fprintf(fout, "{\\s%d{\\*\\atkstyle majorheading}\\qc\\fs32 \\sbasedon0\\snext0 Title;}",
	   TITLE_STYLE);
   fprintf(fout, "{\\s%d{\\*\\atkstyle heading}\\ql\\fi-350\\b\\outlinelevel0 \\sbasedon0\\snext0 heading 1;}",
	   HEADING1_STYLE);
   fprintf(fout, "{\\s%d{\\*\\atkstyle subheading}\\ql\\b\\outlinelevel1 \\sbasedon0\\snext0 heading 2;}\n",
	   HEADING2_STYLE);

   /* The template's other paragraph styles that the document uses, under
    * their ez names, so that Word's own save still has the names. */
   for(i = 0; i < TPL_COUNT; i++)
      if(TplUsed & (1UL << i))
      {
	 TplProps(i, State.CurFontSize, props);
	 fprintf(fout, "{\\s%d{\\*\\atkstyle %s}%s", TPL_STYLE_BASE + i,
		 TplStyles[i].name, props);
	 if(TplStyles[i].outline >= 0)
	    fprintf(fout, "\\outlinelevel%d", TplStyles[i].outline);
	 fprintf(fout, " \\sbasedon0\\snext0 %s;}\n", TplStyles[i].name);
      }
}

/*
 *
 *  Write what ends the RTF header and starts the text, once the
 *  style sheet is complete.
 *
 */
void StartBody(void)
{
   if(!BodyPending)
      return;
   BodyPending = 0;
   fputs("\\ftnbj\\sectd\n", fout);
   fputs("\\linemod0\\linex0\\cols1\\endnhere ", fout);
   fputs("\\pard\\plain ", fout);
}

/*
 *
 *  Write a heading as a paragraph in the style numbered STYLE, with
 *  the formatting PROPS repeated directly, as Word does.  The
 *  paragraph ends with the heading.
 *
 */
static int RHeadingPara(int style, char *props, int transform, int tofind)
{
   int n, ch;
   char outer[TMP_SIZE];

   if(!paragraph)
      fputs("\\par ", fout);
   fprintf(fout, "{\\s%d%s ", style, props);
   paragraph = 0;
   strcpy(outer, ParaStart);
   sprintf(ParaStart, "\\s%d%s ", style, props);
   ParseText(tofind, transform, PRINTTOFILE);
   strcpy(ParaStart, outer);
   if(paragraph)
   {
      /* The text of a region such as a quotation ended its last paragraph
       * itself; the line breaks after it are written as usual. */
      fputs("}\n", fout);
      return CONTINUE;
   }
   fputs("\\par}\n", fout);

   /* The paragraph mark above stands for the first line break after the
    * heading; Newlines() would write one for each blank line. */
   n = 0;
   while((ch = fgetc(fin)) == '\n' || ch == '\r')
   {
      CurrLine++;
      n++;
   }
   ungetc(ch, fin);
   for(; n > 2; n--)
      fputs("\\par\n", fout);
   paragraph = 1;
   return CONTINUE;
}

/*
 *
 *  Write a paragraph of the template style TplStyles[I]: a paragraph in
 *  the style sheet's style of that name, with its formatting repeated
 *  directly.
 *
 */
static int RTplPara(int i, int transform, int tofind)
{
   long oldsize = State.CurFontSize;
   char props[TMP_SIZE];

   TplProps(i, oldsize, props);
   State.CurFontSize += TplStyles[i].bump;
   RHeadingPara(TPL_STYLE_BASE + i, props, transform, tofind);
   State.CurFontSize = oldsize;
   return CONTINUE;
}

/*
 *
 *  Parse through the attributes of a style, and use
 *  RStyleConvert() to actually convert each attribute.
 *  Set up a new entry on the StyleStack that contains
 *  the styleid and its associated expansion string.
 *
 */
int RStyleDefine(char *style_sheet)
{
   char name[TMP_SIZE], type[TMP_SIZE],
        p1[TMP_SIZE], p2[TMP_SIZE], p3[TMP_SIZE], p4[TMP_SIZE],
        ch;
   int i, n;
   struct StyleStackStruct *tmp;
   static int styleid = 0;
   FILE *realout, *scratch = NULL;

   tmp = (struct StyleStackStruct *) malloc(sizeof(struct StyleStackStruct));

   /* fscanf(fin, "%s", name); */
   input_read_up_to_whitespace(name, TMP_SIZE, fin);

   /* A name the standard entries cover (the template's own definition)
    * is read as usual, but its entry is written to a scratch file, so the
    * style sheet has one entry under that name. */
   realout = fout;
   if(TemplateName(name) >= 0 && (scratch = tmpfile()) != NULL)
      fout = scratch;

   fprintf(fout, "{\\s%d ", ++styleid);
   fprintf(fout, "{\\*\\atkstyle %s}", name);
   sprintf(style_sheet + strlen(style_sheet), "%s\n", name);

   tmp->idnum = styleid;
   strcpy(tmp->name, name);
   for(n=0; n<STATES; n++)
   {
      tmp->state_attribute[n] = style_None;
      tmp->modify[n] = 0;
   }
   tmp->state_count = 0;
   tmp->next = Style;
   tmp->string[0] = '\0';
   Style = tmp;

   while(1)
   {
      AbsorbNewlines();
      /* fscanf(fin, "%[^:}]:", type); */
      input_read_up_to_one_of(type, TMP_SIZE, ":}", fin);
      input_match(":", fin);

      if(!strcmp(type, "menu"))
      {
	 sprintf(style_sheet + strlen(style_sheet), "menu:");
         ch = ' ';
         while(ch != ']')
         {
            ch = (char) fgetc(fin);
            sprintf(style_sheet + strlen(style_sheet), "%c", ch);
	 }
         sprintf(style_sheet + strlen(style_sheet), "\n");
      }
      else if(!strcmp(type, "attr"))
      {
	  sprintf(style_sheet + strlen(style_sheet), "attr:");
          /* fscanf(fin, "[%s %s %s ", p1, p2, p3); */
	  input_match("[", fin);
	  input_read_up_to_whitespace(p1, TMP_SIZE, fin);
	  input_skip_whitespace(fin);
	  input_read_up_to_whitespace(p2, TMP_SIZE, fin);
	  input_skip_whitespace(fin);
	  input_read_up_to_whitespace(p3, TMP_SIZE, fin);
	  input_skip_whitespace(fin);

          i = 0;
          while((ch = (char) fgetc(fin)) != ']')
             p4[i++] = ch;
          p4[i] = '\0';

          sprintf(style_sheet + strlen(style_sheet), "[%s %s %s %s]\n", p1, p2, p3, p4);

          /* handle actual conversion to rtf... */
          RStyleConvert(p1, p2, p3, p4, Style);
      }
      else
      {
          ch = ' ';
	  while(ch != ']' && ch != '}')
             ch = (char) fgetc(fin);
	  if(ch == '}')
	     ungetc(ch, fin);
      }

      AbsorbNewlines();
      ch = (char) fgetc(fin);
      if(ch != '}')
         ungetc(ch, fin);
      else
      {
	 sprintf(style_sheet + strlen(style_sheet), ")\n");
         break;
      }
   }

   fprintf(fout, "\\sbasedon0\\snext%d %s;}", styleid, name);
   if(scratch != NULL)
   {
      fclose(scratch);
      fout = realout;
   }
   return CONTINUE;
}

/*
 *
 *  Should only be called for the first occurence of
 *  \define in the ez document.  Standard styles for
 *  footers, headers, footnote reference, and footnote
 *  text are hard coded into the style sheet (as well
 *  as the Normal style).  As long as "\define"'s are
 *  encountered, RStyleDefine is called to handle them.
 *
 */
int RStyleMain(char *command, int transform, int tofind)
{
   char style_sheet[10000];
   char temp[TMP_SIZE], ch;
   int i;
   static int done = 0;

   if(done)
   {
      RDelete(command, transform, tofind);
      return CONTINUE;
   }
   else
      done = 1;

   fputs("{\\stylesheet", fout);
   if(!StdStylesWritten)
      StdStyleEntries();

   sprintf(style_sheet, "%s", "|define(");
   RStyleDefine(style_sheet);
   while(1)
   {
      ch = ' ';
      while(isspace(ch))
      {
         AbsorbNewlines();
         ch = (char) fgetc(fin);
      }
      if(ch != '\\')
      {
         ungetc(ch, fin);
         break;
      }

      ch = (char) fgetc(fin);
      if(ch == '\\' || ch == '{' || ch == '}')
      {
          ungetc(ch, fin);
          ungetc('\\', fin);
          break;
      }

      i = 0;
      while(1)
      {
         if(ch == '{' || isspace(ch))
            break;
         temp[i++] = ch;
         ch = (char) fgetc(fin);
      }
      temp[i] = '\0';

      if(!strcmp(temp, "define"))
      {
	 sprintf(style_sheet + strlen(style_sheet), "|%s(", temp);
         RStyleDefine(style_sheet);
      }
      else
      {
         ungetc(ch, fin);
         for(i--; i>=0; i--)
            ungetc(temp[i], fin);
         ungetc('\\', fin);
         break;
      }
   }

   fputs("}\n", fout);
   fprintf(fout, "{\\*\\atkstylesheet\n%s}", style_sheet);
   StartBody();
   return CONTINUE;
}

/*
 *
 *  Called when a style is encountered inside the document,
 *  so that ez style name can be replaced by style number
 *  and expansion of style attributes.
 *
 */
int RStyleApply(struct StyleStackStruct *tmp)
{
   char ch;
   int k, space;
   int done = 0;
   int do_new = 0;
   long save[STATES];
   long save2[STATES];

/*   fprintf(fout, "{\\s%d%s ", tmp->idnum, tmp->string);*/
   fprintf(fout, "{{\\*\\atkstyle %s}%s", tmp->name, tmp->string);

   space = 0;
   for(k=0; k<=tmp->state_count; k++)
   {
       switch(tmp->state_attribute[k])
       {
	   case style_FontSizeAttr:
	       save[k] = State.CurFontSize;
	       State.CurFontSize += tmp->modify[k];
	       fprintf(fout, "\\fs%ld", State.CurFontSize);
	       space = 1;
	       break;
	   case style_ScriptAttr:
	       save[k] = State.CurScriptMovement;
	       State.CurScriptMovement -= tmp->modify[k];
	       if(State.CurScriptMovement > 0)
		  fprintf(fout, "\\up%ld", State.CurScriptMovement);
	       else
		  fprintf(fout, "\\dn%ld", - State.CurScriptMovement);
	       space = 1;
	       break;
	   case style_LeftMarginAttr:
	       save[k] = State.CurLeftMargin;
               State.CurLeftMargin += tmp->modify[k];
	       if(!paragraph)
               {
		   fputs("\\par", fout);
                   paragraph = 1;
	       }
/*               fprintf(fout, "\\li%d", State.CurLeftMargin);*/
	       space = 1;
               break;
	   case style_RightMarginAttr:
	       save[k] = State.CurRightMargin;
               State.CurRightMargin += tmp->modify[k];
	       if(!paragraph)
               {
		   fputs("\\par", fout);
                   paragraph = 1;
	       }
/*               fprintf(fout, "\\ri%d", State.CurRightMargin);*/
	       space = 1;
               break;
	   case style_IndentAttr:
               save[k] = State.CurLeftIndentation;
               save2[k] = State.CurRightIndentation;
               State.CurLeftIndentation += tmp->modify[k];
               State.CurRightIndentation += tmp->modify[k];
	       if(!paragraph)
		   fputs("\\par", fout);
/*               fprintf(fout, "\\li%d\\ri%d", State.CurLeftIndentation, State.CurRightIndentation);*/
	       space = 1;
               break;
	   case style_None:
	   default:
	       break;
       }
   }
   if(space)
      fputs(" ", fout);

   ch = ' ';
   while(ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r')
   {
      ch = (char) fgetc(fin);
      if(ch=='\n' || ch=='\r')
         Newlines();
   }

   if(ch != '{')
      ungetc(ch, fin);
   
   ParseText('}', NORMAL, PRINTTOFILE);
   fputs("}", fout);

   for(k=0; k<=tmp->state_count; k++)
   {
       switch(tmp->state_attribute[k])
       {
	   case style_FontSizeAttr:
	       State.CurFontSize = save[k];
	       break;
	   case style_ScriptAttr:
	       State.CurScriptMovement = save[k];
	       break;
	   case style_LeftMarginAttr:
               fprintf(fout, "\\li%ld", State.CurLeftMargin);
               State.CurLeftMargin = save[k];
               if(!done)
               {
		   ch = (char) fgetc(fin);
		   if(ch == '\n' || ch == '\r')
		   {
		       CurrLine++;
		       ch = (char) fgetc(fin);
		       if(ch == '\n' || ch == '\r')
			   do_new = 1;
		       else
			   ungetc(ch, fin);
		   }
		   else
		       ungetc(ch, fin);
		   done = 1;
	       }
               break;
	   case style_RightMarginAttr:
               fprintf(fout, "\\ri%ld", State.CurRightMargin);
               State.CurRightMargin = save[k];
               if(!done)
               {
		   ch = (char) fgetc(fin);
		   if(ch == '\n' || ch == '\r')
		   {
		       CurrLine++;
		       ch = (char) fgetc(fin);
		       if(ch == '\n' || ch == '\r')
			   do_new = 1;
		       else
			   ungetc(ch, fin);
		   }
		   else
		       ungetc(ch, fin);
		   done = 1;
	       }
               break;
	   case style_IndentAttr:
               fprintf(fout, "\\li%ld\\ri%ld", State.CurLeftIndentation, State.CurRightIndentation);
               State.CurLeftIndentation = save[k];
	       State.CurRightIndentation = save2[k];
	       ch = (char) fgetc(fin);
	       if(ch == '\n' || ch == '\r')
	       {
		   CurrLine++;
		   ch = (char) fgetc(fin);
		   if(ch == '\n' || ch == '\r')
		       Newlines();
		   else
		       ungetc(ch, fin);
	       }
	       else
		   ungetc(ch, fin);
	       fprintf(fout, "\\par\\li%ld\\ri%ld ", State.CurLeftIndentation, State.CurRightIndentation);
               break;
	   case style_None:
	   default:
	       break;
       }
   }
   if(do_new)
      Newlines();
   if(done)
       fprintf(fout, "\\par\\pard\\li%ld\\ri%ld ", State.CurLeftMargin, State.CurRightMargin);
}

/*
 *
 *  Call the function that handles the particular type
 *  of style attribute.
 *
 */
int RStyleConvert(char *p1, char *p2, char *p3, char *p4, struct StyleStackStruct *tmp)
{
   static struct func_words Attribs[15] = {
      {"LeftMargin",		RSLMargin},
      {"RightMargin",		RSRMargin},
      {"TopMargin",		RSTMargin},
      {"BottomMargin",		RSBMargin},
      {"Indentation",		RSIndent},
      {"InterparagraphSpacing",	RSIpSpacing},
      {"Above",			RSAbove},
      {"Below",			RSBelow},
      {"InterlineSpacing",	RSIlSpacing},
      {"FontFamily",		RSFontFamily},
      {"FontSize",		RSFontSize},
      {"Script",		RSFontScript},
      {"TabChange",		RSTabChange},
      {"FontFace",		RSFontFace},
      {"Justification",		RSJustify}
   };
   int i;

   for(i=0; i<15; i++)
      if(!strcmp(p1, Attribs[i].word))
      {
         Attribs[i].fname(p2, p3, p4, tmp);
         break;
      }
}

/*
 *
 *  Convert the delimeter from whatever it is into twips
 *  for use by rtf.
 *
 *  (A twip is 1/20th of a point)
 *
 */
int Delimeter(char *units, char *n)
{
   struct divider
   {
       char *name;
       float div;
   };
   static struct divider types[UNITS] = {
      {"inch", 45.5},
      {"cm", 114.0},
      {"point", 0.05},
      {"rawdot", 0.05}
   };
   int i, numdel = UNBOUND;

   makelower(units);

   for(i=0; i<UNITS; i++)
      if(!strcmp(units, types[i].name))
      {
         numdel = ((float) atoi(n)) / types[i].div;
         break;
      }

   if(numdel == UNBOUND)
      fprintf(ferr, "*Error:  Unknown unit of measurement, %s.\n", units);

   return(numdel);
}

/*
 *
 *   ConstantMargin
 *   LeftMargin
 *   LeftEdge
 *   RightMargin
 *   RightEdge
 *
 */
int RSLMargin(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   int numdel;

   if((numdel = Delimeter(unit, operand)) == UNBOUND)
      return 0;

   fprintf(fout, "\\li%d ", numdel);
   if(!strcmp(basis, "ConstantMargin"))
      sprintf(tmp->string + strlen(tmp->string), "\\li%d ", numdel);
   else if(!strcmp(basis, "LeftMargin"))
   {
       tmp->modify[tmp->state_count] = numdel;
       tmp->state_attribute[tmp->state_count] = style_LeftMarginAttr;
       tmp->state_count++;
   }
}

/*
 *
 *   ConstantMargin
 *   LeftMargin
 *   LeftEdge
 *   RightMargin
 *   RightEdge
 *
 */
int RSRMargin(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   int numdel;

   if((numdel = Delimeter(unit, operand)) == UNBOUND)
      return 0;

   fprintf(fout, "\\ri%d ", numdel);
   if(!strcmp(basis, "ConstantMargin"))
      sprintf(tmp->string + strlen(tmp->string), "\\ri%d ", numdel);
   else if(!strcmp(basis, "RightMargin"))
   {
       tmp->modify[tmp->state_count] = numdel;
       tmp->state_attribute[tmp->state_count] = style_RightMarginAttr;
       tmp->state_count++;
   }
}

/*
 *
 *   ConstantMargin
 *   TopMargin
 *   TopEdge
 *   BottomMargin
 *   BottomEdge
 *
 */
int RSTMargin(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   int numdel;

   if((numdel = Delimeter(unit, operand)) == UNBOUND)
      return 0;

}

/*
 *
 *   ConstantMargin
 *   TopMargin
 *   TopEdge
 *   BottomMargin
 *   BottomEdge
 *
 */
int RSBMargin(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   int numdel;

   if((numdel = Delimeter(unit, operand)) == UNBOUND)
      return 0;

}

/*
 *
 *   ConstantMargin
 *   PreviousIndentation
 *
 */
int RSIndent(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   int numdel;

   if((numdel = Delimeter(unit, operand)) == UNBOUND)
      return 0;

   if(!strcmp(basis, "ConstantMargin"))
   {
       fprintf(fout, "\\li%d\\ri%d ", numdel, numdel);
       sprintf(tmp->string + strlen(tmp->string), "\\li%d\\ri%d ", numdel, numdel);
   }
   else if(!strcmp(basis, "PreviousIndentation"))
   {
       tmp->modify[tmp->state_count] = numdel;
       tmp->state_attribute[tmp->state_count] = style_IndentAttr;
       tmp->state_count++;
   }
}

int RSIpSpacing(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   int numdel;

   if((numdel = Delimeter(unit, operand)) == UNBOUND)
      return 0;

}

/*
 *
 *   ConstantMargin
 *   AboveSpacing
 *
 */
int RSAbove(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   int numdel;

   if((numdel = Delimeter(unit, operand)) == UNBOUND)
      return 0;

   fprintf(fout, "\\sb%d ", numdel);
   sprintf(tmp->string + strlen(tmp->string), "\\sb%d ", numdel);
}

/*
 *
 *   ConstantMargin
 *   BelowSpacing
 *
 */
int RSBelow(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   int numdel;

   if((numdel = Delimeter(unit, operand)) == UNBOUND)
      return 0;

   fprintf(fout, "\\sa%d ", numdel);
   sprintf(tmp->string + strlen(tmp->string), "\\sa%d ", numdel);
}

/*
 *
 *   ConstantMargin
 *   InterlineSpacing
 *
 */
int RSIlSpacing(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   int numdel;

   if((numdel = Delimeter(unit, operand)) == UNBOUND)
      return 0;

   fprintf(fout, "\\sl%d ", numdel);
   sprintf(tmp->string + strlen(tmp->string), "\\sl%d ", numdel);
}

int RSFontFamily(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   static struct FontStruct type[FTSIZE] = {
       {"Andy",		    NEW_YORK},
       {"AndySans",	    CHICAGO},
       {"AndyType",	    MONACO},
       {"AndySymbol",	    SYMBOL},
       {"Default",	    NEW_YORK}
   };
   int i;

   for(i=0; i<FTSIZE; i++)
      if(!strcmp(basis, type[i].name))
         break;

   if(i<FTSIZE)
   {
      fprintf(fout, "\\f%d ", type[i].num);
      sprintf(tmp->string + strlen(tmp->string), "\\f%d ", type[i].num);
   }
}

/*
 *
 *   PreviousFontSize
 *   ConstantFontSize
 *
 */
int RSFontSize(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   int numdel;

   if((numdel = Delimeter(unit, operand)) == UNBOUND)
      return 0;

   numdel /= 10;
   fprintf(fout, "\\fs%d ", numdel);
   if(!strcmp(basis, "ConstantFontSize"))
      sprintf(tmp->string + strlen(tmp->string), "\\fs%d ", numdel);
   else if(!strcmp(basis, "PreviousFontSize"))
   {
      tmp->modify[tmp->state_count] = numdel;
      tmp->state_attribute[tmp->state_count] = style_FontSizeAttr;
      tmp->state_count++;
   }
}

/*
 *
 *   PreviousScriptMovement
 *   ConstantScriptMovement
 *
 */
int RSFontScript(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   int numdel;

   if((numdel = Delimeter(unit, operand)) == UNBOUND)
      return 0;

   numdel /= 10;
   if(!strcmp(basis, "ConstantScriptMovement"))
   {
      if(numdel<0)
      {
         fprintf(fout, "\\up%d ", - numdel);
         sprintf(tmp->string + strlen(tmp->string), "\\up%d ", - numdel);
      }
      else
      {
         fprintf(fout, "\\dn%d ", numdel);
         sprintf(tmp->string + strlen(tmp->string), "\\dn%d ", numdel);
      }
   }
   else if(!strcmp(basis, "PreviousScriptMovement"))
   {
      fprintf(fout, "\\dn%d ", numdel);
      tmp->state_attribute[tmp->state_count] = style_ScriptAttr;
      tmp->modify[tmp->state_count] = numdel;
      tmp->state_count++;
   }
}

int RSTabChange(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   static struct style_words type[TSIZE] = {
       {"LeftAligned",		"tx"},
       {"RightAligned",		"tqr\\tx"},
       {"CenteredOnTab",	"tqc\\tx"},
       {"CenteredBetweenTab",	"tqc\\tx"},
       {"TabDivide",		"tb"}
   };
   int i;
   int numdel;

   if((numdel = Delimeter(unit, operand)) == UNBOUND)
      return 0;

   for(i=0; i<TSIZE; i++)
      if(!strcmp(basis, type[i].ezword))
         break;

   if(i<TSIZE)
   {
      fprintf(fout, "\\%s%d ", type[i].rtfword, numdel);
      sprintf(tmp->string + strlen(tmp->string), "\\%s%d ", type[i].rtfword, numdel);
   }
}

int RSFontFace(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   static struct style_words type[FSIZE] = {
       {"Plain",	"plain"},
       {"Bold",		"b"},
       {"Italic",	"i"}
   };
   int i;

   for(i=0; i<FSIZE; i++)
      if(!strcmp(basis, type[i].ezword))
         break;

   if(i<FSIZE)
   {
      fprintf(fout, "\\%s ", type[i].rtfword);
      sprintf(tmp->string + strlen(tmp->string), "\\%s ", type[i].rtfword);
   }
}

int RSJustify(char *basis, char *unit, char *operand, struct StyleStackStruct *tmp)
{
   static struct style_words type[JSIZE] = {
       {"LeftJustified",		"ql"},
       {"RightJustified",		"qr"},
       {"LeftAndRightJustified",	"qj"},
       {"LeftThenRightJustified",	"qj"},
       {"Centered",			"qc"}
   };
   int i;

   for(i=0; i<JSIZE; i++)
      if(!strcmp(basis, type[i].ezword))
         break;

   if(i<JSIZE)
   {
      fprintf(fout, "\\%s ", type[i].rtfword);
      sprintf(tmp->string + strlen(tmp->string), "\\%s ", type[i].rtfword);
   }
}

/*
 *
 *  Handle MajorHeading style.
 *
 */
int RMajorHeading(char *command, int transform, int tofind)
{
   int oldsize;
   char props[TMP_SIZE];

   oldsize = State.CurFontSize;
   State.CurFontSize += 8;

   sprintf(props, "\\qc\\fs%ld", State.CurFontSize);
   RHeadingPara(TITLE_STYLE, props, transform, tofind);

   State.CurFontSize = oldsize;
   return CONTINUE;
}

/*
 *
 *  Handle Heading style.
 *
 */
int RHeading(char *command, int transform, int tofind)
{
   return RHeadingPara(HEADING1_STYLE, "\\b\\ql\\fi-350", transform, tofind);
}

/*
 *
 *  Handle SubHeading style.
 *
 */
int RSubHeading(char *command, int transform, int tofind)
{
   return RHeadingPara(HEADING2_STYLE, "\\b\\ql", transform, tofind);
}

/*
 *
 *  Handle Chapter style.
 *
 */
int RChapter(char *command, int transform, int tofind)
{
   return RTplPara(0, transform, tofind);
}

/*
 *
 *  Handle Section style.
 *
 */
int RSection(char *command, int transform, int tofind)
{
   return RTplPara(1, transform, tofind);
}

/*
 *
 *  Handle SubSection style.
 *
 */
int RSubSection(char *command, int transform, int tofind)
{
   return RTplPara(2, transform, tofind);
}

/*
 *
 *  Handle Paragraph style.
 *
 */
int RParagraph(char *command, int transform, int tofind)
{
   return RTplPara(3, transform, tofind);
}

/*
 *
 *  Handle Caption style.
 *
 */
int RCaption(char *command, int transform, int tofind)
{
   return RTplPara(4, transform, tofind);
}

/*
 *
 *  Handle Quotation style.
 *
 */
int RQuotation(char *command, int transform, int tofind)
{
   return RTplPara(5, transform, tofind);
}

/*
 *
 *  Handle Description style.
 *
 */
int RDescription(char *command, int transform, int tofind)
{
   return RTplPara(6, transform, tofind);
}

/*
 *
 *  Handle Example style.
 *
 */
int RExample(char *command, int transform, int tofind)
{
   return RTplPara(7, transform, tofind);
}

/*
 *
 *  Handle Display style.
 *
 */
int RDisplay(char *command, int transform, int tofind)
{
   return RTplPara(8, transform, tofind);
}

/*
 *
 *  Handle Verbatim style.
 *
 */
int RVerbatim(char *command, int transform, int tofind)
{
   return RTplPara(9, transform, tofind);
}
