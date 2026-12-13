/* ********************************************************************** *\
 *         Copyright IBM Corporation 1988,1991 - All Rights Reserved      *
 *        For full copyright information see:'andrew/config/COPYRITE'     *
\* ********************************************************************** */

/*
	$Disclaimer: 
*Permission to use, copy, modify, and distribute this software and its 
*documentation for any purpose is hereby granted without fee, 
*provided that the above copyright notice appear in all copies and that 
*both that copyright notice, this permission notice, and the following 
*disclaimer appear in supporting documentation, and that the names of 
*IBM, Carnegie Mellon University, and other copyright holders, not be 
*used in advertising or publicity pertaining to distribution of the software 
*without specific, written prior permission.
*
*IBM, CARNEGIE MELLON UNIVERSITY, AND THE OTHER COPYRIGHT HOLDERS 
*DISCLAIM ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING 
*ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS.  IN NO EVENT 
*SHALL IBM, CARNEGIE MELLON UNIVERSITY, OR ANY OTHER COPYRIGHT HOLDER 
*BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY 
*DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, 
*WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS 
*ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE 
*OF THIS SOFTWARE.
* $
*/


#define MODE822_NORMAL 1
#define MODE822_FORMAT 2
#define MODE822_FIXEDWIDTH 4
#define MODE822_ROT13 8
/* one-shot: for this one Read/redisplay pass only, force Stage 2's
   htmltext_ToText() plain-text rendering instead of Stage 3's
   htmlatk_Render() styled rendering, for HTML mail whose table layout
   Stage 3 renders badly. Not sticky like the other MODE822_* bits --
   the caller (BSM_ShowHtmlPlainText, messages.c) sets it fresh on
   every redisplay, exactly like MODE822_FIXEDWIDTH/MODE822_ROT13. */
#define MODE822_HTMLPLAINTEXT 16
/* one-shot, same shape as MODE822_HTMLPLAINTEXT above (set fresh on
   each captions_Redisplay() call, not carried forward -- see
   captions__DisplayNewBody()'s MODE822_NORMAL reset in capaux.c,
   which applies to every bit here, not something this bit needs its
   own logic for). Overrides the "ams.loadremoteimages" profile switch
   (options.c) to ON for just this one message's HTML rendering,
   regardless of that switch's saved value -- see the caller
   (BSM_LoadRemoteImages, messages.c) and RenderHtmlPart()'s own note
   in text822.c on why an override can only turn fetching on here, not
   off (the switch being off is the safe default this exists to let
   someone deliberately step around for one message they've decided to
   trust, not something a second control needs to re-enforce). */
#define MODE822_LOADIMAGES 32
/* one-shot, same shape as the two above: show every header of this one
   displayed message, minor headers included, whatever the
   ams.hideminorheaders setting (BSM_ShowAllHeaders, messages.c). */
#define MODE822_ALLHEADERS 64

class text822: text {
    overrides:
      Read(FILE *file, long id) returns long;
      ReadSubString(long pos, FILE *file, boolean quoteCharacters) returns long;
      Write(FILE *file, long writeID, int level) returns long;
      ViewName() returns char *;
      Clear();
      ClearCompletely();
    methods:
      ReadAsText(FILE *file, long id) returns long;
    classprocedures:
      InitializeClass() returns boolean;
      ReadIntoText(struct text *d, FILE *fp, int Mode, char *ContentTypeOverride, int *len, boolean IsReallyTextObject, int *bodystart, int *ignorepos, struct text *auxheadtext) returns boolean;
      ResetGlobalStyle(struct text *t);
    data:
      struct style *InstructionsStyle, *BigBoldStyle;
};
