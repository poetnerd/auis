/* ********************************************************************** *\
 *         Copyright IBM Corporation 1988,1991 - All Rights Reserved      *
 *        For full copyright information see:'andrew/config/COPYRITE'     *
\* ********************************************************************** */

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
 *  $
*/

#ifndef NORCSID
#define NORCSID
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/contrib/zip/lib/RCS/zipvr00.c,v 1.6 1993/06/08 21:29:38 gk5g Exp $";
#endif


 

/* zipvr00.c	Zip PrintView-object				      */
/* Author	TC Peters					      */
/* Information Technology Center	   Carnegie-Mellon University */



/**  SPECIFICATION -- External Facility Suite  *********************************

TITLE	The Zip PrintView-object

MODULE	zipvr00.c

NOTICE	IBM Internal Use Only

DESCRIPTION
	This is the suite of Methods that support the Printing facilities
	of the Zip View-object.

    NB: The comment-symbol "===" indicates areas which are:
	    1 - Questionable
	    OR
	    2 - Arbitrary
	    OR
	    3 - Temporary Hacks
    Such curiosities need be resolved prior to Project Completion...


HISTORY
  03/31/88	Created (TCP)
  11/18/88	Add line-width checking (TCP)
  11/21/88	Fix Poly-Line shading action (TCP)
  06/08/89	Drop troff emission of ".wh -1i, etc" (TCP)
  06/09/89	Accomodate new tmac macros for full-page drawings (TCP)
  07/11/89	Fix Level-One printing (troff macro glitch) (TCP)
		Remove unused troff code and tables.
   08/16/90	Add support for printing with line styles (SCG)

END-SPECIFICATION  ************************************************************/

#include "class.h"
#include <math.h>
#include "view.ih"
#include "environ.ih"
#include "fontdesc.ih"
#include "apts.ih"
#include "zip.ih"
#include "zipv.ih"
#include "zipprint.ih"
#include "txttroff.ih"
#include <string.h>
#include <stdlib.h>
static char * zipprint_Line_Attributes_String(struct zipprint *self);

#define  Data			(self->data_object)
#define  View			(self->view_object)

#define  PrintFile		(Printing->zip_printing_file)
#define  PrintLevel		(Printing->zip_printing_level)
#define  PrintLanguage		(Printing->zip_printing_language)
#define  PrintProcessor		(Printing->zip_printing_processor)
#define  PrintOrientation	(Printing->zip_printing_orientation)
#define  PrintPrefix		(Printing->zip_printing_prefix)
#define  PostScriptLanguage	(PrintLanguage == zip_postscript)
#define  TroffLanguage		(PrintLanguage == zip_troff)
#define  PostScriptProcessor	(PrintProcessor == zip_postscript)
#define  TroffProcessor		(PrintProcessor == zip_troff)

#define  InchWidth		(Printing->zip_printing_inch_width)
#define  InchHeight		(Printing->zip_printing_inch_height)


/*=== PostScript usage should be more sophisticated... ===*/
/* Split up header so module will compile on Suns - tpn */
static char					  ZIP_postscript_header1[] =
"\n\
\\!%!PS-Adobe-2.0 EPSF-1.2\n\
\\!% Begin Zip PostScript Prelude  Version 0.0\n\
\\!gsave  % Save Environment Around Zip Drawing\n\
\\!1 -1 scale\n\
\\!1 setlinewidth  2 setlinejoin\n\
\\!\n\
\\!/zip_Rectangle {\n\
\\!	gsave newpath\n\
\\!	0 setgray /shade exch def\n\
\\!	/B exch def  /R exch def  /T exch def  /L exch def\n\
\\!	L T moveto  R T lineto  R B lineto  L B lineto  L T lineto\n\
\\!	shade 0 gt {gsave shade setgray fill grestore} if\n\
\\!	closepath currentlinewidth 0 gt {stroke} if  grestore\n\
\\!	}def\n\
\\!/zip_Round_Rectangle {\n\
\\!	gsave newpath\n\
\\!	0 setgray /shade exch def\n\
\\!	/YR exch def\n\
\\!	/XR exch def\n\
\\!	/B exch def  /R exch def  /T exch def  /L exch def\n\
\\!	L XR add   T moveto\n\
\\!	R T  R B XR arcto  4 {pop} repeat\n\
\\!	R B  L B XR arcto  4 {pop} repeat\n\
\\!	L B  L T XR arcto  4 {pop} repeat\n\
\\!	L T  R T XR arcto  4 {pop} repeat\n\
\\!	shade 0 gt {gsave shade setgray fill grestore} if\n\
\\!	closepath currentlinewidth 0 gt {stroke}if  grestore\n\
\\!	}def\n\
\\!/zip_Line {\n\
\\!	0 setgray moveto lineto stroke\n\
\\!	}def\n\
";
static char					  ZIP_postscript_header2[] =
"\\!/zip_Poly_Line {\n\
\\!	newpath 0 setgray\n\
\\!	2 sub /npoints exch def\n\
\\!	moveto currentpoint\n\
\\!	/lastY exch def   /lastX exch def\n\
\\!	0 1 npoints {pop lineto} for\n\
\\!	lastx lasty lineto\n\
\\!	/lastx lastX def  /lasty lastY def\n\
\\!	shade 0 gt {gsave shade setgray fill grestore} if\n\
\\!	currentlinewidth 0 gt {stroke} if\n\
\\!	}def\n\
\\!/zip_Trapezoid {\n\
\\!    setgray\n\
\\!    moveto  3 {lineto} repeat\n\
\\!    fill  0 setgray\n\
\\!    }def\n\
\\!/zip_Ellipse {\n\
\\!    moveto  /R exch def\n\
\\!    gsave scale\n\
\\!    currentpoint newpath\n\
\\!    R 0 360 arc  closepath stroke grestore\n\
\\!    }def\n\
\\!/zip_Fill_Ellipse {\n\
\\!    moveto  /R exch def\n\
\\!    gsave scale\n\
\\!    currentpoint newpath\n\
\\!    R 0 360 arc  closepath setgray fill  grestore\n\
\\!    }def\n\
\\!/zip_Center_X {\n\
\\!    stringwidth pop  2 div sx exch sub /sx exch def\n\
\\!    }def\n\
\\!/zip_Right_X {\n\
\\!    stringwidth pop  sx exch sub /sx exch def\n\
\\!    }def\n\
\\!/zip_Middle_Y {\n\
\\!    2 div sy exch sub /sy exch def\n\
\\!    }def\n\
\\!/zip_Bottom_Y {\n\
\\!    sy exch sub /sy exch def\n\
\\!    }def\n\
\\!% End Zip PostScript Prelude\n\
\\!\n\
\\!% Begin Zip Drawing\n\
";


/* ---- printdev mode: coordinates are 1/100 point, y down; the caller has
   set up a y-down point space (see zipview__PrintDevRect) ---- */
#include "printdev.ih"
#include "printfont.ih"
#include "fontdesc.ih"

#define DK_RECT 0
#define DK_RRECT 1
#define DK_ELL 2
#define DK_POLY 3

static void DevLineAttrs(struct zipprint *self)
  {
  struct printdev *d = self->dev;
  char *pat = Printing->zip_printing_line_dash_pattern;

  printdev_SetLineWidth( d, (double) Printing->zip_printing_line_width );
  if ( pat != NULL && pat[0] != 0 )
    printdev_SetDash( d, (double) pat[0], (double) (pat[1] ? pat[1] : pat[0]) );
  else printdev_SetDash( d, 0.0, 0.0 );
  }

static void DevBuild(struct zipprint *self, int kind, double *a, zip_type_point_pairs pts, int n)
  {
  struct printdev *d = self->dev;
  int i;

  switch ( kind )
    {
    case DK_RECT:
      printdev_Rect( d, a[0], a[1], a[2] - a[0], a[3] - a[1] );
      break;
    case DK_RRECT:
      {
      double l = a[0], t = a[1], r = a[2], b = a[3], rx = a[4], ry = a[5], k = 0.5523;
      if ( rx > (r - l) / 2.0 )  rx = (r - l) / 2.0;
      if ( ry > (b - t) / 2.0 )  ry = (b - t) / 2.0;
      printdev_MoveTo( d, l + rx, t );
      printdev_LineTo( d, r - rx, t );
      printdev_CurveTo( d, r - rx + k*rx, t, r, t + ry - k*ry, r, t + ry );
      printdev_LineTo( d, r, b - ry );
      printdev_CurveTo( d, r, b - ry + k*ry, r - rx + k*rx, b, r - rx, b );
      printdev_LineTo( d, l + rx, b );
      printdev_CurveTo( d, l + rx - k*rx, b, l, b - ry + k*ry, l, b - ry );
      printdev_LineTo( d, l, t + ry );
      printdev_CurveTo( d, l, t + ry - k*ry, l + rx - k*rx, t, l + rx, t );
      printdev_ClosePath( d );
      break;
      }
    case DK_ELL:
      printdev_Ellipse( d, a[0] - a[2], a[1] - a[3], 2.0 * a[2], 2.0 * a[3] );
      break;
    case DK_POLY:
      /* like the PostScript zip_Poly_Line: from the origin (a[1], a[2])
	 through every point */
      printdev_MoveTo( d, a[1], a[2] );
      for ( i = 0; i < n; i++ )
	printdev_LineTo( d, pts->zip_points[i].zip_point_x / 100.0,
			 pts->zip_points[i].zip_point_y / 100.0 );
      if ( a[0] != 0.0 )  printdev_ClosePath( d );
      break;
    }
  }

/* fill with the current shade (when fill_ok), then stroke with the current line width */
static void DevShape(struct zipprint *self, int kind, double *a, zip_type_point_pairs pts, int n, int fill_ok)
  {
  struct printdev *d = self->dev;
  double shade = Printing->zip_printing_shade;

  if ( fill_ok && shade > 0.0 )
    {
    printdev_SetRGB( d, shade, shade, shade );
    DevBuild( self, kind, a, pts, n );
    printdev_Fill( d );
    }
  if ( Printing->zip_printing_line_width )
    {
    DevLineAttrs( self );
    printdev_SetRGB( d, 0.0, 0.0, 0.0 );
    DevBuild( self, kind, a, pts, n );
    printdev_Stroke( d );
    }
  }

static void DevDrawString(struct zipprint *self, int x, int y, char *string, long mode, int force_centered)
  {
  struct printdev *d = self->dev;
  double px = x / 100.0, py = y / 100.0, size = self->devfontsize, w;
  long len = strlen( string );

  if ( self->devfont == NULL )  return;
  w = printfont_StringWidth( self->devfont, string, len, size );
  if ( force_centered || (mode & zip_center) )  px -= w / 2.0;
  else if ( mode & zip_right )  px -= w;
  if ( force_centered || (mode & zip_middle) )  py += size / 2.0;
  else if ( mode & zip_bottom )  py += size;
  printdev_Save( d );
  printdev_Translate( d, px, py );
  printdev_Scale( d, 1.0, -1.0 );	/* the page space is y down; text is drawn y up */
  printdev_SetFont( d, self->devfont, size );
  printdev_SetRGB( d, 0.0, 0.0, 0.0 );
  printdev_ShowText( d, 0.0, 0.0, string, len );
  printdev_Restore( d );
  }

int zipprint_Write_Print_Datastream_Header(struct zipprint *self)
  {
  register int				  status = zip_ok;
  register long				  IH72 = 72*InchHeight,
					  IW72 = 72*InchWidth, W, H;
  register char				  *cursor;
  char					  *ZIP_postscript_header;

  IN(zipprint_Write_Print_Datastream_Header);
  if ( self->dev )  return status;
  if ( PostScriptLanguage )
    {
    if ( PrintOrientation == zip_landscape )
      {W = IH72; H = IW72;}
      else
      {W = IW72; H = IH72;}
    if( PrintLevel == 1  &&  TroffProcessor )
      {
      texttroff_BeginDoc( PrintFile );
/*=== fprintf( PrintFile, ".wh -1i\n.rm NP\n.sp -0.5i\n.po 0\n" )*/
      fprintf( PrintFile, ".pl 12i\n.rm NP\n.sp -0.5i\n.po 0\n" );
      }
    if ( TroffProcessor )
      {
      PrintPrefix = "\\!";
      texttroff_BeginPS( PrintFile, W, H );
      }
      else  if ( PostScriptProcessor )
      {
      PrintPrefix = "  ";
      fprintf( PrintFile, "%%!\n" );
      }
    ZIP_postscript_header = malloc(strlen(ZIP_postscript_header1) + strlen(ZIP_postscript_header2) + 1);
    strcpy(ZIP_postscript_header,ZIP_postscript_header1);
    strcat(ZIP_postscript_header,ZIP_postscript_header2);
    cursor = ZIP_postscript_header;
    while ( *cursor )
      {
      if ( *cursor  &&  *cursor == '\n' )
	{
	cursor++;
	if ( *cursor )	*cursor = PrintPrefix[0];
	cursor++;
	if ( *cursor )	*cursor = PrintPrefix[1];
	}
      cursor++;
      }
    fprintf( PrintFile, "%s", ZIP_postscript_header );
    free(ZIP_postscript_header );
    if ( PrintOrientation == zip_landscape )
      {
      fprintf( PrintFile, "%s -90 rotate  -17 0 translate  %% LandScape Mode\n",
	       PrintPrefix );
      }
      else
      fprintf( PrintFile, "%s %d %ld translate  %% Portrait Mode\n",
	       PrintPrefix, 0, -(H-17) );
    fprintf( PrintFile, "%s /width %ld def /height %ld def  %% Set Clip Rectangle\n",
	     PrintPrefix, IW72, IH72 );
    fprintf( PrintFile, "%s newpath 0 0 moveto\n", PrintPrefix );
    fprintf( PrintFile, "%s 0 height lineto width height lineto\n", PrintPrefix );
    fprintf( PrintFile, "%s width 0 lineto 0 0 lineto clip  newpath\n", PrintPrefix );
    }
  else status = zip_failure;
  OUT(zipprint_Write_Print_Datastream_Header);
  return status;
  }

int zipprint_Write_Print_Datastream_Trailer(struct zipprint *self)
  {
  register int				  status = zip_ok;

  IN(zipprint_Write_Print_Datastream_Trailer);
  if ( self->dev )  return status;
  if ( PostScriptLanguage )
    {
    fprintf( PrintFile, "%s grestore  %% Restore Environment Around Zip Drawing\n",
	     PrintPrefix );
    fprintf( PrintFile, "%s %% End Zip Drawing\n", PrintPrefix );
    if ( TroffProcessor )
      {
      if ( PrintOrientation == zip_landscape )
        texttroff_EndPS(PrintFile, (int)(72*InchHeight), (int)(72*InchWidth) );
        else
        texttroff_EndPS(PrintFile, (int)(72*InchWidth), (int)(72*InchHeight) );
      if( PrintLevel == 1 )  texttroff_EndDoc( PrintFile );
      }
      else
      if ( PostScriptProcessor )
	fprintf( PrintFile, "   showpage  %% Emit Zip Drawing\n" );
    }
  else status = zip_failure;
  OUT(zipprint_Write_Print_Datastream_Trailer);
  return status;
  }

long zipprint__Set_Line_Width(struct zipprint *self, long line_width)
  {
  IN(zipprint_Set_Line_Width);
  Printing->zip_printing_line_width = line_width;
  OUT(zipprint_Set_Line_Width);
  }

long zipprint__Ensure_Line_Attributes(struct zipprint *self, zip_type_figure figure)
  {
  register unsigned char		lwidth;
  register long				status = zip_ok;
  char					*pattern = NULL;
  int					offset;
  short					dashtype, value;

  if ((  Printing->zip_printing_line_width =
	 zip_Contextual_Figure_Line_Width( Data, figure )) > 0 )
    {    
    zip_Contextual_Figure_Line_Dash( Data, figure, &pattern, &offset, &dashtype );
    if ( pattern )
    {
      Printing->zip_printing_line_dash_pattern = pattern;
      Printing->zip_printing_line_dash_offset = offset;
    }
    else Printing->zip_printing_line_dash_pattern = NULL;
    if (( value = zip_Contextual_Figure_Line_Cap( Data, figure )) != -1 )
      Printing->zip_printing_line_cap = value;
    else       Printing->zip_printing_line_cap = graphic_CapButt;
    if (( value = zip_Contextual_Figure_Line_Join( Data, figure )) != -1 )
      Printing->zip_printing_line_join = value;
    else Printing->zip_printing_line_join = graphic_JoinMiter;
    }
    else Printing->zip_printing_line_dash_pattern = NULL;
    return status;
  }

static char * zipprint_Line_Attributes_String(struct zipprint *self)
  {
  static char			string[300];
  char				temp[100], *p;
  short				cap, join;

    switch ( Printing->zip_printing_line_cap )
    {
	case graphic_CapNotLast:
	case graphic_CapButt: cap = 0; break;
	case graphic_CapRound: cap = 1; break;
	case graphic_CapProjecting: cap = 2; break;
    }
    switch ( Printing->zip_printing_line_join )
    {
	case graphic_JoinMiter: join = 0; break;
	case graphic_JoinRound: join = 1; break;
	case graphic_JoinBevel: join = 2; break;
    }
    sprintf( string, "%s %d setlinecap %d setlinejoin %d setlinewidth\n", PrintPrefix, cap, join, Printing->zip_printing_line_width );
    if ( Printing->zip_printing_line_dash_pattern )
    {
      sprintf( temp, "%s [", PrintPrefix );
      strcat( string, temp ); 
      p = Printing->zip_printing_line_dash_pattern;
      while( *p != 0 )
      {
	sprintf( temp, "%d ", *p );
	strcat( string, temp );
	p++;
      }
      sprintf( temp, "] %d setdash\n", Printing->zip_printing_line_dash_offset );
      strcat( string, temp );
    }
    else
    {
	sprintf( temp, "%s [] 0 setdash\n", PrintPrefix );
	strcat( string, temp );
    }
    return string;
  }

long zipprint__Set_Shade(struct zipprint *self, long shade)
  {
  IN(zipprint_Set_Shade);
  if ( shade )
    {
    Printing->zip_printing_shade = (100.0 - (shade - 1.0)) / 100.0;
    if ( Printing->zip_printing_shade <= 0.01 )
      Printing->zip_printing_shade = 0.02;
    }
    else
    Printing->zip_printing_shade = 0.0;
  OUT(zipprint_Set_Shade);
  }

long zipprint__Move_To(struct zipprint *self, int x, int y)
  {
  IN(zipprint__Move_To);
  if ( self->dev ) { printdev_MoveTo( self->dev, x/100.0, y/100.0 ); return zip_ok; }
  if ( PostScriptLanguage )
    fprintf( PrintFile, "%s newpath %.2f %.2f moveto\n", PrintPrefix, x/100.0, y/100.0 );
  OUT(zipprint__Move_To);
  }

long zipprint__Draw_To(struct zipprint *self, long x, long y)
  {
  IN(zipprint__Draw_To);
  if ( self->dev ) { printdev_LineTo( self->dev, x/100.0, y/100.0 ); return zip_ok; }
  if ( PostScriptLanguage )
    fprintf( PrintFile, "%s %.2f %.2f lineto\n", PrintPrefix, x/100.0, y/100.0 );
  OUT(zipprint__Draw_To);
  }

long zipprint__Close_Path(struct zipprint *self)
  {
  IN(zipprint__Close_Path);
  if ( self->dev )
    {
    printdev_ClosePath( self->dev );
    if ( Printing->zip_printing_line_width ) { DevLineAttrs( self ); printdev_SetRGB( self->dev, 0.0, 0.0, 0.0 ); }
    printdev_Stroke( self->dev );
    return zip_ok;
    }
  if ( PostScriptLanguage )
    fprintf( PrintFile, "%s closepath stroke\n", PrintPrefix );
  OUT(zipprint__Close_Path);
  }

long zipprint__Draw_Multi_Line(struct zipprint *self, int npoints, int x_origin, int y_origin, zip_type_point_pairs points)
  {
  register long				  i, count, nchunks, remainder;
  register float			  shade = 0.0;

  IN(zipprint__Draw_Multi_Line);
  DEBUGdt(Points,npoints);
  if ( self->dev )
    {
    double a[3];
    int closed = ( x_origin == points->zip_points[npoints-1].zip_point_x  &&
		   y_origin == points->zip_points[npoints-1].zip_point_y );
    double shade = Printing->zip_printing_shade;
    a[0] = closed ? 1.0 : 0.0;
    a[1] = x_origin / 100.0;
    a[2] = y_origin / 100.0;
    if ( npoints < 1 )  return zip_ok;
    if ( closed && shade > 0.0 )
      {
      printdev_SetRGB( self->dev, shade, shade, shade );
      DevBuild( self, DK_POLY, a, points, npoints );
      printdev_Fill( self->dev );
      }
    if ( Printing->zip_printing_line_width )
      {
      DevLineAttrs( self );
      printdev_SetRGB( self->dev, 0.0, 0.0, 0.0 );
      DevBuild( self, DK_POLY, a, points, npoints );
      printdev_Stroke( self->dev );
      }
    return zip_ok;
    }
  if ( PostScriptLanguage )
    {
    i = 0 ;
    if ( x_origin == points->zip_points[npoints-1].zip_point_x  &&
	 y_origin == points->zip_points[npoints-1].zip_point_y )
      shade = zipprint_Printing_Shade( self );
    fprintf( PrintFile, "%s", zipprint_Line_Attributes_String( self ));
    fprintf( PrintFile, "%s /lastx %.2f def /lasty %.2f def /shade %.2f def\n",
	     PrintPrefix, x_origin/100.0, y_origin/100.0,
	     shade );
    nchunks = npoints / 200;
    remainder = npoints % 200;
    while ( i < npoints )
      {
      count = 0;
      fprintf( PrintFile, "%s ", PrintPrefix );
      while( count < 5 && ((i + count) < npoints) )
        {
        fprintf( PrintFile, " %.2f %.2f",
                 points->zip_points[i+count].zip_point_x/100.0,
                 points->zip_points[i+count].zip_point_y/100.0);
        if ( nchunks && (( (i + count + 1) % 200 ) == 0 ))
          fprintf( PrintFile, "\n%s 200 zip_Poly_Line", PrintPrefix );
    	if ( count == 5 )  fprintf( PrintFile, "\n%s ", PrintPrefix );
        count++;
        }
      fprintf( PrintFile, "\n" );
      i += count;
      }
    if (remainder) fprintf( PrintFile,"%s %ld zip_Poly_Line\n", PrintPrefix, remainder );
    }
  OUT(zipprint__Draw_Multi_Line);
  }

static   char   ZIP_pending_font[100] = ".ft R\n.ps 12"; /*=== improve ===*/
static   int CURRENTFONTSIZE;/*===*/

long zipprint__Draw_String(struct zipprint *self, int x, int y, char *string, long mode)
  {
  char					 *expansion,
					 *s, *t;
  register boolean			  force_centered = false;

  IN(zipprint__Draw_String);
  if ( mode == NULL )
    force_centered = true;
  if ( self->dev ) { DevDrawString( self, x, y, string, mode, force_centered ); return zip_ok; }
  if ( PostScriptLanguage )
    {
    expansion = t = (char *) malloc( 2 * strlen( string ) + 1 );
    s = string;
    while ( *s )
      {
      if ( *s == '('  ||  *s == ')'  ||  *s == '\\'  ||  *s == '/' )
	*t++ = '\\';
      *t++ = *s++;
      }
    *t = 0;
    fprintf( PrintFile, "%s gsave 1 -1 scale\n", PrintPrefix );
    fprintf( PrintFile, "%s /sx %.2f def  /sy %.2f neg def\n", PrintPrefix, x/100.0, y/100.0 );
    if ( (mode & zip_center)  ||  force_centered )
      fprintf( PrintFile, "%s (%s) zip_Center_X\n", PrintPrefix, expansion );
    else if ( mode & zip_right )
      fprintf( PrintFile, "%s (%s) zip_Right_X\n", PrintPrefix, expansion );
/*===*/
    if ( (mode & zip_middle)  ||  force_centered )
      fprintf( PrintFile, "%s %d zip_Middle_Y\n", PrintPrefix, CURRENTFONTSIZE );
    else if ( mode & zip_bottom )
      fprintf( PrintFile, "%s %d zip_Bottom_Y\n", PrintPrefix, CURRENTFONTSIZE);
/*===*/
    fprintf( PrintFile, "%s sx sy moveto (%s) show grestore\n", PrintPrefix, expansion );
    free( expansion );
    }
  OUT(zipprint__Draw_String);
  }

/* FaceCode flags */
#define ZIP_BoldFace 1
#define ZIP_ItalicFace 2
#define ZIP_ShadowFace 4
#define ZIP_FixedWidthFace 010


long zipprint__Change_Font(struct zipprint *self, struct fontdesc *font)
  {
  register char				 *font_family;
  char					  face[50], ItalObl[20], Default[20];
  register int				  font_face;
  register int				  font_height;
  register int				  status = zip_success;

  IN(zipprint__Change_Font);
  font_family = fontdesc_GetFontFamily( font );
  font_face   = fontdesc_GetFontStyle( font );
  font_height = fontdesc_GetFontSize( font );
CURRENTFONTSIZE=font_height;
  DEBUGst(Family,font_family);
  DEBUGdt(Face,  font_face);
  DEBUGdt(Height,font_height);
  if ( self->dev )
    {
    char *fam = fontdesc_GetFontFamily( font );
    long pfstyle = 0;
    self->devfontsize = fontdesc_GetFontSize( font );
    if ( self->devfontsize < 1.0 )  self->devfontsize = 1.0;
    if ( font_face & ZIP_BoldFace )  pfstyle |= printfont_BOLD;
    if ( font_face & ZIP_ItalicFace )  pfstyle |= printfont_ITALIC;
    self->devfont = printfont_Lookup( fam != NULL ? fam : "andysans", pfstyle );
    if ( self->devfont == NULL )  self->devfont = printfont_Lookup( "andysans", pfstyle );
    return zip_ok;
    }
  *face = *ItalObl = *Default = 0;
if(apts_CompareStrings("andysans",font_family)==0)strcpy(font_family,"Helvetica");
else
if(apts_CompareStrings("andy",font_family)==0)strcpy(font_family,"Times");
  if ( PostScriptLanguage )
    {
    if ( strcmp( font_family, "Times" ) == 0 )
      {
      strcpy( ItalObl, "Italic" );
      strcpy( Default, "-Roman" );
      }
    else if ( strcmp( font_family, "Helvetica" ) == 0 ||
              strcmp( font_family, "Courier" ) == 0 )
      {
      strcpy( ItalObl, "Oblique" );
      }
    switch ( font_face )
      {
      case ZIP_BoldFace + ZIP_ItalicFace: sprintf( face, "-Bold%s", ItalObl );
                                          break;
      case ZIP_BoldFace:                  sprintf( face, "-Bold" );
                                          break;
      case ZIP_ItalicFace:                sprintf( face, "-%s", ItalObl );
                                          break;
      default:                            sprintf( face, "%s", Default );
                                          break;
      }
    sprintf( ZIP_pending_font, "/%s%s findfont %d scalefont setfont\n",
                               font_family, face, font_height );
    fprintf( PrintFile, "%s /%s%s findfont %d scalefont setfont\n", PrintPrefix,
                               font_family, face, font_height );
    DEBUGst(Pending-Font,ZIP_pending_font);
    }
  OUT(zipprint__Change_Font);
  return status;
  }

long zipprint__Restore_Font(struct zipprint *self)
  {
  IN(zipprint__Restore_Font);
  OUT(zipprint__Restore_Font);
  }

long zipprint__Draw_Line(struct zipprint *self, int x1, int y1, int x2, int y2)
  {
  IN(zipprint__Draw_Line);
  if ( self->dev )
    {
    if ( Printing->zip_printing_line_width )
      {
      printdev_MoveTo( self->dev, x1/100.0, y1/100.0 );
      printdev_LineTo( self->dev, x2/100.0, y2/100.0 );
      DevLineAttrs( self );
      printdev_SetRGB( self->dev, 0.0, 0.0, 0.0 );
      printdev_Stroke( self->dev );
      }
    return zip_ok;
    }
  if ( PostScriptLanguage )
    {
    if ( zipprint_Printing_Line_Width( self ) )
      {
        fprintf( PrintFile, "%s", zipprint_Line_Attributes_String( self ));
        fprintf( PrintFile, "%s %.2f %.2f %.2f %.2f zip_Line\n", PrintPrefix,
			x2/100.0, y2/100.0, x1/100.0, y1/100.0 );
      }
    }
  OUT(zipprint_Draw_Line);
  }

long zipprint__Draw_Rectangle(struct zipprint *self, long left, long top, long right, long bottom)
  {
  static char				  format[] =
"%s %.2f %.2f %.2f %.2f %.2f zip_Rectangle\n";


  IN(zipprint__Draw_Rectangle);
  if ( self->dev )
    {
    double a[4];
    a[0] = left/100.0; a[1] = top/100.0; a[2] = right/100.0; a[3] = bottom/100.0;
    DevShape( self, DK_RECT, a, NULL, 0, 1 );
    return zip_ok;
    }
  if ( PostScriptLanguage )
    {
    fprintf( PrintFile, "%s", zipprint_Line_Attributes_String( self ));
    fprintf( PrintFile, format, PrintPrefix,
	     left/100.0, top/100.0, right/100.0, bottom/100.0,
	     zipprint_Printing_Shade( self ));
    }
  OUT(zipprint_Draw_Rectangle);
  }

long zipprint__Draw_Round_Rectangle(struct zipprint *self, long left, long top, long right, long bottom, long x_radius, long y_radius)
  {
  static char				  format[] =
"%s %.2f %.2f %.2f %.2f %.2f %.2f %.2f zip_Round_Rectangle\n";

  IN(zipprint__Draw_Round_Rectangle);
  if ( self->dev )
    {
    double a[6];
    a[0] = left/100.0; a[1] = top/100.0; a[2] = right/100.0; a[3] = bottom/100.0; a[4] = x_radius/100.0; a[5] = y_radius/100.0;
    DevShape( self, DK_RRECT, a, NULL, 0, 1 );
    return zip_ok;
    }
  if ( PostScriptLanguage )
    {
    fprintf( PrintFile, "%s", zipprint_Line_Attributes_String( self ));
    fprintf( PrintFile, format, PrintPrefix,
	     left/100.0, top/100.0, right/100.0, bottom/100.0,
	     x_radius/100.0, y_radius/100.0,
	     zipprint_Printing_Shade( self ));
    }
  OUT(zipprint__DrawRound_Rectangle);
  }

long zipprint__Draw_Circle(struct zipprint *self, int x_center, int y_center, int x_radius)
  {
  zipprint_Draw_Ellipse( self, x_center, y_center, x_radius, x_radius );
  }

long zipprint__Draw_Ellipse(struct zipprint *self, int x_center, int y_center, int x_radius, int y_radius)
  {
  register float			  x_scale, y_scale;

  IN(zipprint__Draw_Ellipse);
  DEBUGdt(X_radius,x_radius);  DEBUGdt(Y_radius,y_radius);
  if ( x_radius == 0 )	x_radius = 1;
  if ( y_radius == 0 )	y_radius = 1;
  if ( self->dev )
    {
    double a[4];
    a[0] = x_center/100.0; a[1] = y_center/100.0; a[2] = x_radius/100.0; a[3] = y_radius/100.0;
    DevShape( self, DK_ELL, a, NULL, 0, 1 );
    return zip_ok;
    }
  if ( PostScriptLanguage )
    {
    if ( x_radius > y_radius )
      {
      y_scale = (1.0*y_radius) / (1.0*(x_radius) ? (x_radius) : 1);
      x_scale = 1.0;
      }
    else
      {
      y_scale = 1.0;
      x_scale = (1.0*x_radius) / (1.0*(y_radius) ? (y_radius) : 1);
      }
    DEBUGgt(X_scale,x_scale);  DEBUGgt(Y_scale,y_scale);
    if ( zipprint_Printing_Shade( self ) )
      {
      fprintf( PrintFile, "%s %.2f %.2f %.2f %.2f %.2f %.2f zip_Fill_Ellipse\n", PrintPrefix,
		    zipprint_Printing_Shade( self ),
                    x_scale, y_scale,
                    ( y_scale == 1.0 ) ? y_radius/100.0 : x_radius/100.0,
		    x_center/100.0, y_center/100.0 );

      }
    if ( zipprint_Printing_Line_Width( self ) )
      {
      fprintf( PrintFile, "%s", zipprint_Line_Attributes_String( self ));
      fprintf( PrintFile, "%s %.2f %.2f %.2f %.2f %.2f zip_Ellipse\n", PrintPrefix,
                    x_scale, y_scale,
                    ( y_scale == 1.0 ) ? y_radius/100.0 : x_radius/100.0,
		    x_center/100.0, y_center/100.0 );
      }
    }
  OUT(zipprint__Draw_Ellipse);
  }

long zipprint__Draw_Arc( self, x_center, y_center,
		    x_radius, y_radius, x_start, y_start, x_end, y_end )
  register struct zipprint	         *self;
  register long				  x_center, y_center,
					  x_radius, y_radius,
					  x_start, y_start,
					  x_end, y_end;
  {
  register float			  start_angle, end_angle, theta,
		    			  x_scale, y_scale;
  static char				  format[] =
"%s /cmtx matrix currentmatrix def %.2f %.2f moveto gsave \
 %.2f %.2f scale currentpoint newpath %.2f %.2f %.2f arcn \
 cmtx setmatrix stroke grestore\n";

  if ( self->dev )
    {
    if ( Printing->zip_printing_line_width )
      {
      double cx = x_center/100.0, cy = y_center/100.0, rx = x_radius/100.0, ry = y_radius/100.0;
      double a0 = atan2( (double)(y_center - y_start), (double)(x_start - x_center) );
      double a1 = atan2( (double)(y_center - y_end), (double)(x_end - x_center) );
      double sweep = a0 - a1, t;
      int i, n;
      /* clockwise (decreasing y-up angle) from start to end, as the PostScript path's arcn */
      if ( sweep <= 0.0 )  sweep += 2.0 * 3.14159265358979;
      n = (int)( sweep / 0.1 ) + 2;
      for ( i = 0; i <= n; i++ )
	{
	t = a0 - sweep * i / n;
	if ( i == 0 )  printdev_MoveTo( self->dev, cx + rx * cos(t), cy - ry * sin(t) );
	else  printdev_LineTo( self->dev, cx + rx * cos(t), cy - ry * sin(t) );
	}
      DevLineAttrs( self );
      printdev_SetRGB( self->dev, 0.0, 0.0, 0.0 );
      printdev_Stroke( self->dev );
      }
    return zip_ok;
    }
  if ( PostScriptLanguage )
    {
    if ( zipprint_Printing_Line_Width( self ) )
      {
      if ( x_radius > y_radius )
        {
        y_scale = (1.0*y_radius) / (1.0*(x_radius) ? (x_radius) : 1);
        x_scale = 1.0;
        }
        else
        {
        y_scale = 1.0;
        x_scale = (1.0*x_radius) / (1.0*(y_radius) ? (y_radius) : 1);
        }
      theta = atan2( 1.0 * ((y_center - y_start) ? (y_center - y_start) : 1),
		     1.0 * ((x_start - x_center) ? (x_start - x_center) : 1) );
      start_angle = 360.0 * (theta / (2.0 * 3.14159));
      theta = atan2( 1.0 * ((y_center - y_end) ? (y_center - y_end) : 1),
		     1.0 * ((x_end - x_center) ? (x_end - x_center) : 1 ) );
      end_angle = 360.0 * (theta / (2.0 * 3.14159));
      fprintf( PrintFile, "%s", zipprint_Line_Attributes_String( self ));
      fprintf( PrintFile, format, PrintPrefix,
        x_center/100.0, y_center/100.0, x_scale, -y_scale,
       ( y_scale == 1.0 ) ? y_radius/100.0 : x_radius/100.0,
        start_angle, end_angle );
      }
    }
  }

long zipprint__Arc_To( self, x_center, y_center, x_radius,
		  y_radius, x_start, y_start, x_end, y_end )
  register struct zipprint	         *self;
  register int				  x_center, y_center;
  register int				  x_radius, y_radius;
  register int				  x_start, y_start;
  register int				  x_end, y_end;
  {
  register int				  x1, y1;

  if ( self->dev )  return zip_ok;	/* unused by any zip object; not drawn in printdev mode */
  if ( PostScriptLanguage )
    {
    if ( zipprint_Printing_Line_Width( self ) )
      {
      x1 = ( x_center == x_start ) ? x_end : x_start;
      y1 = ( y_center == y_start ) ? y_end : y_start;
      fprintf( PrintFile, "%s", zipprint_Line_Attributes_String( self ));
      fprintf( PrintFile, "%s %.2f %.2f %.2f %.2f %.2f arcto stroke 4 {pop} repeat\n", PrintPrefix,
                       x1/100.0, y1/100.0, x_end/100.0, y_end/100.0, x_radius/100.0 );
      }
    }
  }

long zipprint__Fill_Trapezoid(struct zipprint *self, int x1, int y1, int x2, int y2, int l1, int l2, char pattern)
  {
  register long				  x3, x4;
  register float			  gray = 1.0;

  if ( self->dev )
    {
    double g = 1.0;
    long X3 = x2 + l2, X4 = x1 + l1;
    switch ( pattern )
      {
      case '\002': g = 0.9; break;
      case '\004': g = 0.7; break;
      case '\010': g = 0.5; break;
      case '\014': g = 0.3; break;
      case '\016': g = 0.1; break;
      case '\020': g = 0.0; break;
      default: g = 1.0;
      }
    printdev_SetRGB( self->dev, g, g, g );
    printdev_MoveTo( self->dev, x1/100.0, y1/100.0 );
    printdev_LineTo( self->dev, x2/100.0, y2/100.0 );
    printdev_LineTo( self->dev, X3/100.0, y2/100.0 );
    printdev_LineTo( self->dev, X4/100.0, y1/100.0 );
    printdev_ClosePath( self->dev );
    printdev_Fill( self->dev );
    return 0;
    }
  if ( PostScriptLanguage )
    {
    DEBUGdt(X1,x1);    DEBUGdt(Y1,y1);
    DEBUGdt(X2,x2);    DEBUGdt(Y2,y2);
    DEBUGdt(L1,l1);    DEBUGdt(L2,l2);
    switch ( pattern )  /*=== HM shade font characters only!! ===*/
      {
    case '\002': gray = 0.9;               break;
    case '\004': gray = 0.7;               break;
    case '\010': gray = 0.5;               break;
    case '\014': gray = 0.3;               break;
    case '\016': gray = 0.1;               break;
    case '\020': gray = 0.0;               break;
   default:   gray = 1.0;
      }
    x3 = x2 + l2;
    x4 = x1 + l1;
    DEBUGdt(X3,x3);
    DEBUGdt(X4,x4);
    fprintf( PrintFile, "%s %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %f zip_Trapezoid\n", PrintPrefix,
                x1/100.0, y1/100.0, x2/100.0, y2/100.0, x3/100.0, y2/100.0,
		x4/100.0, y1/100.0, gray );
  }
  return 0;
  }

long zipprint__Try_Printing_Exception_Handler(struct zipprint *self, zip_type_printing printing)
  {
/*===
  if ( PrintingExceptionHandler )
    {
    (*PrintingExceptionHandler)( self, printing );
    return true;
    }
    else
===*/
    return zip_Try_general_Exception_Handler( Data );
  }
