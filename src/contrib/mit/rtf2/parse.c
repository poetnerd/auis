/*  
 parse.c of

 Rtf2: a facility to convert RTF files to files 
 compatible with the ATK file format.

 Rtf2 is copyright (c) 1991 by the Massachusetts Institute of Technology.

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

 $Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/contrib/mit/rtf2/RCS/parse.c,v 1.1 1994/02/02 19:03:33 susan Exp $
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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/contrib/mit/rtf2/RCS/parse.c,v 1.1 1994/02/02 19:03:33 susan Exp $";
#endif


#include <stdio.h>
#include <ctype.h>
#include "rtf2.h"
#include "input.h"

extern TABLE Table;

/*extern int R2UniqueID();*/


/*
 *
 *  Takes care of the beginning of the input and output files.
 *    adds needed styles
 *    detects character set
 */
void ParseMain(char *Filein, char *Fileout)
{
  int in, token, foundver = 0;
  char ch, tmp_instruction[TMP_SIZE];

  CurrLine=1;
/*  token = R2UniqueID();*/
  token = 20001;
  MasterToken = token;

  fprintf(fout, "\\begindata{text, %d}\n", MasterToken);
  fprintf(fout, "\\textdsversion{%d}\n", TextDSVersion);
  /* Without a template ez knows no style names, and draws \bold,
   * \italic and \bigger as plain text.  A TEMPLATE annotation from
   * 2rtf (R2Hidden) can add another one; ez merges them. */
  fputs("\\template{default}\n", fout);

  printf("* Processing file %s\n", Filein);
  printf("* Translating to %s\n\n", Fileout);

  /* Checks that beginning of rtf file is: "{\rtf" */

  AbsorbSpace();
  ch = (char) getc(fin);
  if(ch != '{')
    {
      printf("* %s: %s is not an RTF file.\n", me, Filein);
      CloseFiles();
      exit(1);
    }

  while((in = getc(fin)) != EOF)
    {
      ch = (char) in;
      if(ch=='\\')
	break;
    }

  if(in == EOF)
    {
      printf("* %s: %s is not an RTF file.\n",
	     me, Filein);
      CloseFiles();
      exit(1);
    }

  GetInstruction(tmp_instruction, sizeof tmp_instruction);
  makelower(tmp_instruction);

  if(strncmp(tmp_instruction, "rtf", 3))
     {
       printf("* %s: %s is not an RTF file.\n", me, Filein);
       CloseFiles();
       exit(1);
     }

  sscanf(tmp_instruction, "rtf%d", &foundver);

  if(foundver > RTFverceiling)
    {
      printf("* %s: Only RTF versions %d and lower supported.\n", 
	     me, RTFverceiling);
      printf("  File %s is written in RTF version %d.\n", Filein,
	     foundver);
      CloseFiles();
      exit(1);
    }

  printf("RTF version %d detected.\n", foundver);

  while((in = getc(fin)) != EOF)
    {
      ch = (char) in;
      if(ch=='\\')
	  break;
    }

  if(in == EOF)
    {
      printf("* %s: %s is not an RTF file.\n",
	     me, Filein);
      CloseFiles();
      exit(1);
    }

  /*  Looks for character set declaration */

  GetInstruction(tmp_instruction, sizeof tmp_instruction);
  makelower(tmp_instruction);

  if(!strcmp(tmp_instruction, "ansi"))
    {
      CharSet = ANSI;
      printf("ANSI Character set detected.\n");
    }
  else if(!strcmp(tmp_instruction, "mac"))
    {
      CharSet = MAC;
      printf("Macintosh Character set detected.\n");
    }
  else if(!strncmp(tmp_instruction, "pc", 2))
    {
      CharSet = PC;
      printf("IBM PC Character set detected.\n");
    }
  else
    {
      printf("* %s: Character set not specified.\n", me);
      exit(1);
    }

  ParseText(EOF, NORMAL, PRINTTOFILE);
  CloseFiles();
  printf("* Finished processing %ld lines of %s.\n", CurrLine, Filein);
}


/*
 *
 *  Actually goes through the input file, character by
 *  character, and detects commands and performs the
 *  appropriate action.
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
  TABLE tmp;
  int in, braces=0;
  int counted = (!action && tofind == '}');

  if(counted)
    GroupDepth++;

  while((in = fgetc(fin)) != tofind)
    {
      if(in == EOF)
	break;
      ch = (char) in;
      if(ch == '\\')
	{
	  ch = (char) fgetc(fin);
	  if(ch=='\\' || ch=='{' || ch=='}')
	    {
	      /* Backslash characters */

	      if(!action)
		{
		  sprintf(tmp_instruction, "\\%c", ch);
		  fputs(tmp_instruction, fout);
		}
	    }
	  else if(ch==':')
	    {
	      if(!action)
		fputs("++", fout);
	    }
	  else if(ch == '\n' || ch == '\r')
	    {
	      /* A backslash before a line break is a paragraph break. */
	      CurrLine++;
	      if(!action)
		Execute("par");
	    }
	  else if(ch != '\0' && index(RTFchars, ch))
	    {
	      if(!action)
		ExecuteSpecial(ch);
	    }
	  else
	    {
	      /* rtf commands */

	      ungetc(ch, fin);
	      GetInstruction(tmp_instruction, sizeof tmp_instruction);
	      instruction[0] = '\0';
	      sscanf(tmp_instruction, "%254[A-Za-z]", instruction);
	      makelower(instruction);
	      tmp = FindNode(RTFCOLUMN, instruction);
	      if(tmp == NULL && (!action))
		{
		  /* Unknown control words have no ez equivalent; dropping
		   * them keeps the datastream well formed. */
		  if(FirstWarning(instruction))
		      fprintf(ferr, "* RTF command \\%s not recognized (reported once)\n",
			      instruction);
		}
	      else if((tmp != NULL) && (!action))
		if(Execute(tmp_instruction) == tofind)
		  break;

	    }
	}
      else if(ch=='\r' || ch=='\n')
	CurrLine++;
      else if(ch=='}')
	{
	  if(tofind == EOF)
	    {
	      printf("Closing brace found.  RTF File closed.\n");
	      if(!action)
		{
		  CloseGroupStyles(0);
		  CloseBraces();
		}
	      return(CurrLine++);
	    }
	  /* The brace closes an enclosing group; leave it for that group. */
	  ungetc(ch, fin);
	  return(CurrLine);
	}
      else if((ch=='{') && (!action))
	{
	  /* A group ends with the character formatting it began with. */
	  STYLESAVE saved;

	  SaveStyles(&saved);
	  R2Begin();
	  RestoreStyles(&saved);
	}
      else if((ch=='{') && (action))
	   ParseText('}', NORMAL, action);
   
      else if(!action)
	{
	  /* Perform transformations */

	  if(!transform)
	    fputc(ch, fout);
	  else if(transform == LOWERCASE && isupper(ch))
	    fputc(tolower(ch), fout);
	  else if(transform == CAPS && islower(ch))
	    fputc(toupper(ch), fout);
	  else
	    fputc(ch, fout);
	}
    }

  /* The group is over: the paragraph and group styles opened in it end
   * with it. */
  if(counted)
    {
      CloseGroupStyles(GroupDepth);
      GroupDepth--;
    }

  if(tofind == EOF)
    {
      if(!action)
	{
	  CloseGroupStyles(0);
	  CloseBraces();
	}
      return(CurrLine);
    }
  else if(tofind < 256)
    {
      ch = (char) fgetc(fin);
      if(ch != '\n' && ch != '\r')
	ungetc(ch, fin);
      else
	CurrLine++;
    }
  return(CurrLine);
}


/*
 *
 *  Look up command in table created from the trans file.
 *
 */
TABLE FindNode(int field, char *string)
{
  TABLE tmp=Table;

  if(field == RTFCOLUMN)
    {
      while(tmp != NULL)
	{
	  if(!strcmp(tmp->rtfword, string))
	    return(tmp);
	  else
	    tmp = tmp->next;
	}
      return(NULL);
    }
  
  if(field == EZCOLUMN)
    {
      while(tmp != NULL)
	{
	  if(!strcmp(tmp->ez.word, string))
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
 *  Handle special rtf characters.
 *
 */
int ExecuteSpecial(char character)
{
  TABLE tmp;
  char string[2];
  
  sprintf(string, "%c", character);
  
  tmp = FindNode(RTFCOLUMN, string);
  
  if(tmp == NULL)
    {
      fprintf(ferr, "* Fatal error:\n* %s: %s\n%s%c%s\n%s\n%s\n",        me,
	      "  Defective translation table:  ~", 
	      "  RTFchars entry promises meaning for \"", character, "\",",
	      "  but there is no corresponding entry.",
	      "  Program terminating.");
      exit(1);
    }
  else
    return Execute(string);
}


/*
 *
 *  Read command in from the input file.
 *
 */
/* The caller's buffer holds the command: allocating one per call leaked
 * it at every control word. */
char *GetInstruction(char *instruction, size_t size)
{
  char character;
  int in;
  size_t n = 0;

  memset(instruction, 0, size);

  in = fgetc(fin);
  if(in == EOF)
    return(instruction);
  character = (char) in;
  if(character == '\\' || character == '{' || character == '}')
    {
      ungetc(character, fin);
      return(instruction);
    }
  if(!isalpha((unsigned char) character))
    {
      /* A control symbol is one character long, with no delimiter. */
      instruction[0] = character;
      if(character == '\n' || character == '\r')
	CurrLine++;
      return(instruction);
    }

  /* A control word is its letters and then an optional parameter, a
   * minus sign and digits; the first other character ends it.  Only a
   * space after it belongs to it and is used up; any other character
   * is text, and stays in the input. */
  instruction[n++] = character;
  while((in = fgetc(fin)) != EOF && isalpha((unsigned char) in))
    if(n < size - 1)
      instruction[n++] = (char) in;

  if(in == '-')
    {
      int next = fgetc(fin);

      if(next != EOF && isdigit((unsigned char) next))
	{
	  if(n < size - 1)
	    instruction[n++] = '-';
	  in = next;
	}
      else
	{
	  if(next != EOF)
	    ungetc(next, fin);
	  ungetc(in, fin);
	  return(instruction);
	}
    }
  while(in != EOF && isdigit((unsigned char) in))
    {
      if(n < size - 1)
	instruction[n++] = (char) in;
      in = fgetc(fin);
    }

  if(in != EOF && in != ' ')
    ungetc(in, fin);
  return(instruction);
}



/*
 *
 *  Read in the delimiter associated with INSTRUCTION,
 *  if any, then call the associated function with the
 *  appropriate parameters.
 *
 */
int Execute(char *instruction)
{
  TABLE tmp;
  char alphastring[TMP_SIZE], numdelstring[TMP_SIZE];
  int i, j, numdel, lettersaintover, unaryminusfound;

  alphastring[0]='\0';
  numdelstring[0]='\0';
  lettersaintover = 1;
  unaryminusfound = 0;

  for(i=0; i<strlen(instruction); i++)
       {
	 if(((isalpha(instruction[i])) || (index(RTFchars, instruction[i]) && instruction[i]!='-') || (!strcmp(instruction, "-"))) && lettersaintover)

	      sprintf(alphastring + strlen(alphastring), "%c", instruction[i]);
      else if(instruction[i]=='-' && !unaryminusfound)
	{
	  unaryminusfound = 1;
	  lettersaintover = 0;
	  sprintf(numdelstring, "-");
	}
      else if(isdigit(instruction[i]))
	{
	  lettersaintover = 0;
	  sprintf(numdelstring + strlen(numdelstring), "%c", instruction[i]);
	}
      else
	{
	  /* A delimiter such as the ';' ending a table entry: the command
	   * proper is over. */
	  break;
	}
    }

  numdel = atoi(numdelstring);
  tmp = FindNode(RTFCOLUMN, alphastring);
  if(tmp == NULL)
    return CONTINUE;

  /* Formatting that only repeats the style of the paragraph is left out. */
  if(R2Redundant(alphastring, numdelstring[0] != '\0', numdel))
    {
      Skipped = 1;
      return CONTINUE;
    }

  /* \ulnone is \ul0 under another name. */
  if(!strcmp(alphastring, "ulnone"))
    {
      strcpy(numdelstring, "0");
      numdel = 0;
    }

  /* An environment word given an explicit zero, as in \b0, switches that
   * attribute off.  ez environments nest rather than toggle, so that one
   * style is closed, and the ones opened inside it are opened again. */
  if(!(tmp->mode & (COMMAND | NAKED | QUOTEDCHAR)) && numdelstring[0] == '0'
     && numdelstring[1] == '\0')
    {
      CloseStyle(tmp->ez.word);
      Skipped = 1;
      return CONTINUE;
    }

  if(tmp->mode & QUOTEDCHAR)
    {
      fputc(tmp->ez.quote, fout);
      return CONTINUE;
    }
  else if(tmp->mode & NAKED)
    {
      if(!(tmp->mode & COMMAND))
	return(ReplaceText(tmp->ez.word, tmp->mode, ' '));
      else
	return(tmp->ez.fun(alphastring, numdel, ' '));
    }
  else
    {
      int result;

      if(!(tmp->mode & COMMAND))
	result = ReplaceText(tmp->ez.word, tmp->mode, '}');
      else
	result = tmp->ez.fun(alphastring, numdel, '}');
      /* The command read the rest of its group, and a word inside it may
       * have left Skipped set; R2Begin must not read on for this one. */
      Skipped = 0;
      return(result);
    }
}


/*
 *
 *  If the INSTRUCTION is naked, write the instruction to
 *  the outfile, either with or without empty braces, as
 *  appropriate.  Otherwise, write the instruction and
 *  continue processing the file.
 *
 */
int ReplaceText(char *instruction, int mode, char tofind)
{
  int i;

  if(mode & NAKED)
    {
      fprintf(fout, "\n\\%s", instruction);      
      if(!(mode & SUPPRESSDELS))
	fputs("{}\n", fout);
      else
	fputs("\n", fout);
      return CONTINUE;
    }
  else
    {
      /* Only this style, and what was opened inside it, ends here: the
       * styles of the enclosing groups stay open. */
      STYLESAVE saved;

      SaveStyles(&saved);
      OpenStyle(instruction);

      ParseText(tofind, NORMAL, PRINTTOFILE);

      RestoreStyles(&saved);
      return tofind;
    }
}
