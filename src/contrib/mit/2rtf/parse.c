/*  
 parse.c of

 2rtf: a facility to convert files in the ATK file format to files compatible with the RTF format.

 Scribetext is copyright (c) 1989, 1990 by the Massachusetts Institute of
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

 $Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/contrib/mit/2rtf/RCS/parse.c,v 1.1 1994/02/02 19:05:34 susan Exp $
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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/contrib/mit/2rtf/RCS/parse.c,v 1.1 1994/02/02 19:05:34 susan Exp $";
#endif


#include <stdio.h>
#include <ctype.h>
#include "2rtf.h"
#include "input.h"

extern struct TableStruct *Table;
extern struct StyleStackStruct *Style;



/*
 *
 *  Return 1 if the first command after the datastream header of the
 *  input is \define.  The input is read ahead and put back.
 *
 */
static int StartsWithDefine(void)
{
  static char *header[] = {"\\begindata{", "\\textdsversion{", "\\template{"};
  char buf[8192];
  char *p, *eol;
  long pos = ftell(fin);
  size_t n;
  int i, again, found = 0;

  if(pos < 0)
    return 0;
  n = fread(buf, 1, sizeof(buf) - 1, fin);
  buf[n] = '\0';
  fseek(fin, pos, SEEK_SET);

  p = buf;
  do
    {
      again = 0;
      while(isspace((unsigned char) *p))
	p++;
      for(i = 0; i < 3; i++)
	if(!strncmp(p, header[i], strlen(header[i])))
	  {
	    eol = strchr(p, '\n');
	    if(eol != NULL)
	      {
		p = eol + 1;
		again = 1;
	      }
	    break;
	  }
    }
  while(again);
  if(!strncmp(p, "\\define{", 8))
    found = 1;
  return found;
}

/*
 *
 *  Handle standard beginning to all rtf files.  Make main
 *  call to ParseText(), Close files when done.  Print
 *  useful messages to users.
 *
 */
void ParseMain(char *Filein, char *Fileout)
{
  CurrLine=1;

  /* ez text is ISO 8859-1; Windows ANSI agrees with it for accented letters,
   * and the codes above 127 are written as \'xx so the file stays 7-bit. */
  fprintf(fout, "{\\rtf%d\\ansi\\ansicpg1252\\deff%d ", RTFVersion, NEW_YORK);

  /* font table - standard */

  fprintf(fout, "{\\fonttbl");
  fprintf(fout, "{\\f%d\\fswiss Chicago;}", CHICAGO);
  fprintf(fout, "{\\f%d\\froman New York;}", NEW_YORK);
  fprintf(fout, "{\\f%d\\fmodern Monaco;}", MONACO);
  fprintf(fout, "{\\f%d\\ftech Symbol;}", SYMBOL);
  fprintf(fout, "}");

  /* color table - may be omitted */

  /* The style sheet belongs in the header, before the text starts.  A
   * document that defines styles gets it from them (RStyleMain);
   * any other gets the standard entries now. */
  BodyPending = 1;
  ScanTemplateStyles();
  if(!StartsWithDefine())
    {
      fputs("{\\stylesheet", fout);
      StdStyleEntries();
      fputs("}\n", fout);
      StartBody();
    }

  printf("* Processing manuscript file %s\n", Filein);
  printf("* Translating to %s\n\n", Fileout);

  ParseText(EOF, NORMAL, PRINTTOFILE);
  StartBody();
  CloseFiles();
  printf("* Finished processing %ld lines of %s.\n", CurrLine, Filein);
}


/*
 *
 *  tofind:     used to tell when this recursion of
 *              ParseText should fall back.
 *  transform:  used to check if individual characters
 *              should be transformed into anything.
 *              i.e. change to all caps
 *  action:     if set to PRINTTOFILE (0), normal
 *              parsing occurs.  Presently the only
 *              other option is NOP, which causes
 *              everything to be passed over until
 *              tofind is encountered, at which point
 *              it falls back.
 *
 */
long int ParseText(int tofind, int transform, int action)
{
   char ch, instruction[TMP_SIZE], tmp_instruction[TMP_SIZE];
   struct TableStruct *tmp;
   struct StyleStackStruct *stytmp;
   int in;

   while((in = fgetc(fin)) != tofind)
   {
      ch = (char) in;
      if(paragraph && ch != '\\' && ch != '\n' && ch != '\r')
         paragraph = 0;
      if(ch == '\\')
      {
         ch = (char) fgetc(fin);
	 if((ch == '\\' || ch == '{' || ch == '}') && (!action))
            fprintf(fout, "\\%c", ch);
         else if(isspace(ch))
            continue;
	 else
	 {
	    ungetc(ch, fin);
	    GetInstruction(tmp_instruction, sizeof tmp_instruction);
	    makelower(tmp_instruction);
	    tmp = FindNode(EZCOLUMN, tmp_instruction);
	    if(tmp == NULL && (!action))
	    {
               /* Check if command is in stylesheet before
                  declaring an error. */

               stytmp = Style;
               while(stytmp != NULL)
               {
                  if(!strcmp(tmp_instruction, stytmp->name))
                     break;
                  stytmp = stytmp->next;
	       }

               if(stytmp == NULL)
               {
		 /* Because we don't interpret templates, we may find one of
		  * these.  Signal an error, and insert the command as a
		  * style annotation. */
		 if(FirstWarning(tmp_instruction))
		     fprintf(ferr, "* EZ command %s not recognized (reported once)\n",
			     tmp_instruction);
		 fprintf(fout, "{{\\*\\atkstyle %s}", tmp_instruction);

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
		 putc('}', fout);
	       }
               else
               {
                  RStyleApply(stytmp);
	       }
            }
	    else if(tmp != NULL && !action)
               if(Execute(tmp_instruction, transform) == tofind)
	          break;
	 }
      }   
      else if(ch == '\r' || ch == '\n')
         Newlines();
      else if(ch == '\t')
         fputs("\\tab ", fout);
      else if(ch == '{' || ch == '}')
         ;	/* An unmatched brace would unbalance the RTF groups. */
      else if(!action)
      {
         if(!transform)
         {
            if((unsigned char) ch >= 0x80)
               fprintf(fout, "\\'%02x", (unsigned char) ch);
            else
               fputc(ch, fout);
         }
         else if(transform == INDEX && ch == '+')
         {
            ch = (char) fgetc(fin);
            if(ch == '+')
	       fputs("\\:", fout);
            else
            {
               ungetc(ch, fin);
               fputs("+", fout);
	    }
         }
         else if(transform == HEADER && ch == '$')
         {
            ch = (char) fgetc(fin);
            if(ch == '$')
               fputs("$", fout);
            else
            {
		sprintf(tmp_instruction, "$");
		while(isalpha(ch))
		{
		    sprintf(tmp_instruction + strlen(tmp_instruction), "%c", ch);
		    ch = (char) fgetc(fin);
		}
		ungetc(ch, fin);
                makelower(tmp_instruction);
	        tmp = FindNode(EZCOLUMN, tmp_instruction);
                if(tmp != NULL)
                {
                   if(!(tmp->mode & COMMAND))
                      fprintf(fout, "\\%s ", tmp->rtf.word);
                   else
                      tmp->rtf.fun(tmp_instruction, transform, tofind);
		}
                else
                   fputs(tmp_instruction, fout);
	    }
	 }
	 else if(transform == LOWERCASE && isupper(ch))
	    fputc(tolower(ch), fout);
	 else if(transform == CAPS && islower(ch))
	    fputc(toupper(ch), fout);
	 else if((unsigned char) ch >= 0x80)
	    fprintf(fout, "\\'%02x", (unsigned char) ch);
	 else
	    fputc(ch, fout);
      }	
   }
  
   if(tofind == EOF)
      return(CurrLine++);
/*   else if(tofind < 256)
   {
      ch = (char) fgetc(fin);
      if(ch != '\n' && ch != '\r')
	 ungetc(ch, fin);
      else
         Newlines();
   }*/

   return(CurrLine);
}


/*
 *
 *  Look up string in internal translation table.
 *
 */
struct TableStruct * FindNode(int field, char *string)
{
  struct TableStruct *tmp=Table;

  if(field == EZCOLUMN)
    {
      while(tmp != NULL)
	{
	  if(!strcmp(tmp->ezword, string))
	    return(tmp);
	  else
	    tmp = tmp->next;
	}
      return(NULL);
    }
  
  if(field == RTFCOLUMN)
    {
      while(tmp != NULL)
	{
	  if(!strcmp(tmp->rtf.word, string))
	    return(tmp);
	  else
	    tmp = tmp->next;
	}
      return(NULL);    
    }

  printf("* Unknown error!\n* %s:debug  Invalid mode sent to FindNode().\n", me);
  exit(1);
}

/*
 *
 *  Read in commands that occur after "\".
 *
 */
/* The caller's buffer holds the command: allocating one per call leaked
 * it at every command, and the old append had no length limit. */
char *GetInstruction(char *instruction, size_t size)
{
  char character;
  int in;
  size_t n = 0;

  instruction[0] = '\0';

  while((in = fgetc(fin)) != EOF)
    {
      character = (char) in;
      if(character == '{' || character == '\\')
      {
        ungetc(character, fin);
        return(instruction);
      }
      else if(character == ' ' || character == '\t')
        return(instruction);
      else if(character == '\n' || character == '\r')
      {
        Newlines();
	return(instruction);
      }
      else if(n < size - 1)
	{
	  instruction[n++] = character;
	  instruction[n] = '\0';
	}
    }
  
  fprintf(ferr, "* Error:\n* %s: %s\n%s  ", me,
	  "Failure to find instruction after '@' character detected...",
	  "End of file reached.");

  CloseFiles();
  /* The files are closed: stop here rather than return to a caller that
   * would write to them (this used to fall off the end of the function). */
  exit(1);
}


/*
 *
 *  Handle instruction read by GetInstruction() accordingly.
 *
 */
int Execute(char *instruction, int transform)
{
  struct TableStruct *tmp;
  char ch, close;

  tmp = FindNode(EZCOLUMN, instruction);

  if(tmp->mode & QUOTEDCHAR)
    fputc(tmp->rtf.quote, fout);
  else if(tmp->mode & NAKED)
    {
      if(!(tmp->mode & COMMAND))
	ReplaceText(tmp->rtf.word, tmp->mode, transform, ' ');
      else
	return(tmp->rtf.fun(instruction, transform, ' '));
    }
  else
    {
      ch = ' ';
      while(ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r')
	{
	  ch = (char) fgetc(fin);
	  if(ch=='\n' || ch=='\r')
	    Newlines();
	}
      
      if(ch == '{')
	 if(!(tmp->mode & COMMAND))
	    ReplaceText(tmp->rtf.word, tmp->mode, transform, '}');
	 else
	    return(tmp->rtf.fun(instruction, transform, '}'));
      else
	{
	  fprintf(ferr, "* Fatal error:\n* %s: Lack of parameters for command %s\n%s", me,
		  tmp->ezword, "Program terminating");
	  exit(1);
	}
    }
  return CONTINUE;
}


/*
 *
 *  Make simple replacement of text if ezword was not
 *  mapped to a command in the transtable.
 *
 */
int ReplaceText(char *instruction, int mode, int transform, char tofind)
{
  if(mode & NAKED)
     fprintf(fout, "\n\\%s ", instruction);
  else
  {
     fprintf(fout, "{\\%s ", instruction);

     ParseText(tofind, transform, PRINTTOFILE);

     fputc('}', fout);
  }
}
