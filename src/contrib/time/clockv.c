/* ********************************************************************** *\
 *         Copyright IBM Corporation 1991 - All Rights Reserved           *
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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/contrib/time/RCS/clockv.c,v 1.7 1994/01/31 22:23:34 rr2b Exp $";
#endif

#include <andrewos.h>
#include <math.h>
#include <class.h>
#include <graphic.ih>
#include <observe.ih>
#include <proctbl.ih>
#include <view.ih>
#include <clockv.eh>
#include <util.h>
#include <rect.h>
#include <printdev.ih>
#include <printfont.ih>
#include <print.ih>
static boolean HandGeometry(long width, long height, double theta, int radius, enum border_shapes shape, long *px1, long *py1, long *px2, long *py2);
static boolean LabelGeometry(long width, long height, double theta, int radius, enum border_shapes shape, long *px, long *py);
static long BorderGeometry(long width, long height, int border_width, struct rectangle *border);
static void MenuSetLabels(struct clockview *self, char *format);
static void MenuSetSeconds(struct clockview *self, char *format);
static void MenuSetShape(struct clockview *self, char *format);
static void MenuSetTicks(struct clockview *self, char *format);
static void PlotLabels(struct clockview *self, double theta, int radius, char *label, enum border_shapes shape);
static void PlotPoints(struct clockview *self, double theta, int radius, int thickness, enum border_shapes shape);
static void Redraw(struct clockview *self);

/* Defined constants and macros */
#define MENUTITLE "Clock %s,%s"
#define PI (double)3.14159265358979
#define HOURSTORADIANS(x) ((15.0-(x))/6.0*PI)
#define MINUTESTORADIANS(x) ((75.0-(x))/30.0*PI)

/* External Declarations */

/* Forward Declarations */

/* Global Variables */
static struct menulist *clockview_menulist = NULL;
static char *label_set1[3][1] = {{"12"}, {"XII"}, {"Twelve"}};
static char *label_set4[3][4] = {{"12", "3", "6", "9"},
				   {"XII", "III", "VI", "IX"},
				   {"Twelve", "Three", "Six", "Nine"}};
static char *label_set12[3][12] = {{"12", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11"},
				   {"XII", "I", "II", "III", "IIII", "V", "VI", "VII", "VIII", "IX", "X", "XI"},
				   {"Twelve", "One", "Two",
				      "Three", "Four", "Five",
				      "Six", "Seven", "Eight",
				      "Nine", "Ten", "Eleven"}};


static void MenuSetShape(struct clockview *self, char *format)
{
  struct clock *b = (struct clock *) clockview_GetDataObject(self);
  struct clock_options *options;

  options = clock_GetOptions(b);
  switch (format[0]) {
  case 'A':
    options->border_shape = circle;
    break;
  case 'B':
    options->border_shape = square;
    break;
  case '1':
    options->border_width = 0;
    break;
  case '2':
    options->border_width = 1;
    break;
  case '3':
    options->border_width = 2;
    break;
  }
  clock_SetOptions(b, options);
}


static void MenuSetLabels(struct clockview *self, char *format)
{
  struct clock *b = (struct clock *) clockview_GetDataObject(self);
  struct clock_options *options;
  int style;

  options = clock_GetOptions(b);
  if (options->num_labels > 0) {
    switch (options->labels[0][0]) {
    case '1':
      style = 0;
      break;
    case 'X':
      style = 1;
      break;
    case 'T':
      style = 2;
      break;
    default:
      style = 0;
      break;
    }
  } else {
    style = 0;
  }

  switch (format[0]) {
  case 'A':
    options->num_labels = 0;
    options->labels = NULL;
    break;
  case 'B':
    options->num_labels = 1;
    options->labels = label_set1[style];
    break;
  case 'C':
    options->num_labels = 4;
    options->labels = label_set4[style];
    break;
  case 'D':
    options->num_labels = 12;
    options->labels = label_set12[style];
    break;
  case '1':
  case '2':
  case '3':
    style = (int)(format[0] - '1');
    switch(options->num_labels) {
    case 1:
      options->labels = label_set1[style];
      break;
    case 4:
      options->labels = label_set4[style];
      break;
    default:
      options->labels = label_set12[style];
      options->num_labels = 12;
      break;
    }
  }
  clock_SetOptions(b, options);
}


static void MenuSetTicks(struct clockview *self, char *format)
{
  struct clock *b = (struct clock *) clockview_GetDataObject(self);
  struct clock_options *options;

  options = clock_GetOptions(b);
  switch (format[0]) {
  case 'A':
    options->major_ticks = 0;
    options->minor_ticks = 0;
    break;
  case 'B':
    options->major_ticks = 1;
    options->minor_ticks = 4;
    break;
  case 'C':
    options->major_ticks = 4;
    options->minor_ticks = 12;
    break;
  case 'D':
    options->major_ticks = 12;
    options->minor_ticks = 60;
    break;
  }
  clock_SetOptions(b, options);
}


static void MenuSetSeconds(struct clockview *self, char *format)
{
  struct clock *b = (struct clock *) clockview_GetDataObject(self);
  struct clock_options *options;

  options = clock_GetOptions(b);
  switch (format[0]) {
  case 'A':
    options->seconds_length = 0;
    break;
  case 'B':
    options->seconds_length = 100;
    break;
  case 'C':
    options->seconds_length = -20;
    break;
  }
  clock_SetOptions(b, options);
}


boolean clockview__InitializeClass(struct classheader *c)
{
/* 
  Initialize all the class data.
*/
  struct proctable_Entry *proc = NULL;
  char menuname[255];

  clockview_menulist = menulist_New();

  proc = proctable_DefineProc("clock-set-num-labels", (procedure) MenuSetShape, &clockview_classinfo, NULL, "Set the clock inset's shape parameters.");
  sprintf(menuname, MENUTITLE, "Shape~10", "Circle~1");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "A", 0);
  sprintf(menuname, MENUTITLE, "Shape~10", "Square~2");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "B", 0);
  sprintf(menuname, MENUTITLE, "Shape~10", "No border~11");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "1", 0);
  sprintf(menuname, MENUTITLE, "Shape~10", "Thin border~12");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "2", 0);
  sprintf(menuname, MENUTITLE, "Shape~10", "Thick border~13");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "3", 0);

  proc = proctable_DefineProc("clock-set-labels", (procedure) MenuSetLabels, &clockview_classinfo, NULL, "Set the clock inset's label parameters.");
  sprintf(menuname, MENUTITLE, "Labels~11", "None~1");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "A", 0);
  sprintf(menuname, MENUTITLE, "Labels~11", "1  (12)~2");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "B", 0);
  sprintf(menuname, MENUTITLE, "Labels~11", "4 (12  3  6  9)~3");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "C", 0);
  sprintf(menuname, MENUTITLE, "Labels~11", "12 (12  1  2 ...)~4");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "D", 0);

  sprintf(menuname, MENUTITLE, "Labels~11", "Arabic (12)~11");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "1", 0);
  sprintf(menuname, MENUTITLE, "Labels~11", "Roman (XII)~12");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "2", 0);
  sprintf(menuname, MENUTITLE, "Labels~11", "English (Twelve)~13");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "3", 0);

  proc = proctable_DefineProc("clock-set-ticks", (procedure) MenuSetTicks, &clockview_classinfo, NULL, "Set the clock inset's tick count parameters.");
  sprintf(menuname, MENUTITLE, "Ticks~12", "None~1");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "A", 0);
  sprintf(menuname, MENUTITLE, "Ticks~12", "1 / 4~2");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "B", 0);
  sprintf(menuname, MENUTITLE, "Ticks~12", "4 / 12~3");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "C", 0);
  sprintf(menuname, MENUTITLE, "Ticks~12", "12 / 60~4");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "D", 0);

  proc = proctable_DefineProc("clock-set-seconds", (procedure) MenuSetSeconds, &clockview_classinfo, NULL, "Set the clock inset's seconds hand parameters.");
  sprintf(menuname, MENUTITLE, "Seconds~13", "No Second Hand~1");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "A", 0);
  sprintf(menuname, MENUTITLE, "Seconds~13", "Radial Hand~2");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "B", 0);
  sprintf(menuname, MENUTITLE, "Seconds~13", "Floating Tick~3");
  menulist_AddToML(clockview_menulist, NewString(menuname), proc, "C", 0);

  return(TRUE);
}


boolean clockview__InitializeObject(struct classheader *c, struct clockview *self)
{
/*
  Set up the data for each instance of the object.
*/
  self->need_full_update = TRUE;
  if (!(self->cursor = cursor_Create(self))) return(FALSE);
  cursor_SetStandard(self->cursor, Cursor_Gunsight);
  self->ml = menulist_DuplicateML(clockview_menulist, self);
  self->last_options_timestamp = 0;

  return(TRUE);
}


void clockview__FinalizeObject(struct classheader *c, struct clockview *self)
{
  if (self->cursor) cursor_Destroy(self->cursor);
  self->cursor = NULL;
  if (self->ml) menulist_Destroy(self->ml);
  self->ml = NULL;
  return;
}



/* The face geometry is shared by the screen and the printed face: each
   function takes the face's size in pixels (its origin is 0, 0) and gives
   the pixel positions. */

/* Where the label at angle theta goes (its centre).  FALSE: no label. */
static boolean LabelGeometry(long width, long height, double theta, int radius, enum border_shapes shape, long *px, long *py)
{
  long max_radius;
  long x0, y0, x1, y1, x2, y2;

  if (radius == 0) return(FALSE);

  max_radius = MIN(width, height)/2;

  /* center */
  x0 = (width)/2;
  y0 = (height)/2;
  if (radius>0) {
    /* normal hand, from center */
    x2 = (x0) + (max_radius*((double)radius/100.0*cos(theta)));
    y2 = (y0) - (max_radius*((double)radius/100.0*sin(theta)));
    x1 = x0;
    y1 = y0;
  } else {
    /* hand from edge */
    if (shape == circle) {
      x1 = (x0) + (max_radius*((1.0 + (double)radius/100.0)*cos(theta)));
      y1 = (y0) - (max_radius*((1.0 + (double)radius/100.0)*sin(theta)));
    } else {
      /* Canonicalize theta */
      while (theta>2*PI) theta = theta-2*PI;
      if (theta<0) theta = theta+2*PI;

      if ((theta < PI/4.0) || (theta >= 7.0*PI/4.0)) {
	x1 = max_radius;
	y1 = max_radius*tan(theta);
      } else if ((theta >= PI/4.0) && (theta < 3.0*PI/4.0)) {
	x1 = -max_radius*tan(theta-PI/2.0);
	y1 = max_radius;
      } else if ((theta >= 3.0*PI/4.0) && (theta < 5.0*PI/4.0)) {
	x1 = -max_radius;
	y1 = -max_radius*tan(theta-PI);
      } else {
	y1 = -max_radius;
	x1 = max_radius*tan(theta-3.0*PI/2.0);
      }
      x1 = x0 + x1;
      y1 = y0 - y1;
      x2 = (x1) + (max_radius*((double)radius/-100.0*cos(theta+PI)));
      y2 = (y1) - (max_radius*((double)radius/-100.0*sin(theta+PI)));
      x1 = x2;
      y1 = y2;
    }
  }
  *px = x1;
  *py = y1;
  return(TRUE);
}


/* The end points of the hand, tick or label tick at angle theta: from
   (*px1, *py1) to (*px2, *py2).  FALSE: nothing to draw. */
static boolean HandGeometry(long width, long height, double theta, int radius, enum border_shapes shape, long *px1, long *py1, long *px2, long *py2)
{
  long max_radius;
  long x0, y0, x1, y1, x2, y2;
  
  if (radius == 0) return(FALSE);

  max_radius = MIN(width-1, height-1)/2;

  /* center */
  x0 = (width-1)/2;
  y0 = (height-1)/2;
  if (radius>0) {
    /* normal hand, from center */
    x2 = (x0) + (max_radius*((double)radius/100.0*cos(theta)));
    y2 = (y0) - (max_radius*((double)radius/100.0*sin(theta)));
    x1 = x0;
    y1 = y0;
  } else {
    /* hand from edge */
    if (shape == circle) {
      x1 = (x0) + (max_radius*((1.0 + (double)radius/100.0)*cos(theta)));
      y1 = (y0) - (max_radius*((1.0 + (double)radius/100.0)*sin(theta)));
      x2 = (x0) + (max_radius*cos(theta));
      y2 = (y0) - (max_radius*sin(theta));
    } else {
      /* Canonicalize theta */
      while (theta>2*PI) theta = theta-2*PI;
      if (theta<0) theta = theta+2*PI;

      if ((theta < PI/4.0) || (theta >= 7.0*PI/4.0)) {
	x1 = max_radius;
	y1 = max_radius*tan(theta);
      } else if ((theta >= PI/4.0) && (theta < 3.0*PI/4.0)) {
	x1 = -max_radius*tan(theta-PI/2.0);
	y1 = max_radius;
      } else if ((theta >= 3.0*PI/4.0) && (theta < 5.0*PI/4.0)) {
	x1 = -max_radius;
	y1 = -max_radius*tan(theta-PI);
      } else {
	y1 = -max_radius;
	x1 = max_radius*tan(theta-3.0*PI/2.0);
      }
      x1 = x0 + x1;
      y1 = y0 - y1;
      x2 = (x1) + (max_radius*((double)radius/-100.0*cos(theta+PI)));
      y2 = (y1) - (max_radius*((double)radius/-100.0*sin(theta+PI)));
    }
  }
  *px1 = x1;
  *py1 = y1;
  *px2 = x2;
  *py2 = y2;
  return(TRUE);
}


/* The border's box inside a face of the given size; returns the face's
   smaller dimension (less one pixel). */
static long BorderGeometry(long width, long height, int border_width, struct rectangle *border)
{
  long min_dimension;

  width--;
  height--;
  min_dimension = MIN(width, height);
  border->left = (width-min_dimension+border_width)/2;
  border->top = (height-min_dimension+border_width)/2;
  border->width = min_dimension - border_width + (width-min_dimension+border_width)%2;
  border->height = min_dimension - border_width + (height-min_dimension+border_width)%2;
  return(min_dimension);
}


static void PlotLabels(struct clockview *self, double theta, int radius, char *label, enum border_shapes shape)
{
  struct rectangle rect;
  long x, y;

  clockview_GetLogicalBounds(self, &rect);
  if (!LabelGeometry(rect.width, rect.height, theta, radius, shape, &x, &y)) return;
  clockview_MoveTo(self, rect.left + x, rect.top + y);
  clockview_DrawString(self, label,  graphic_BETWEENLEFTANDRIGHT | graphic_BETWEENTOPANDBOTTOM);
}


static void PlotPoints(struct clockview *self, double theta, int radius, int thickness, enum border_shapes shape)
{
  struct rectangle rect;
  long x1, y1, x2, y2;

  clockview_GetLogicalBounds(self, &rect);
  if (!HandGeometry(rect.width, rect.height, theta, radius, shape, &x1, &y1, &x2, &y2)) return;
  clockview_SetLineWidth(self, thickness);
  clockview_MoveTo(self, rect.left + x1, rect.top + y1);
  clockview_DrawLineTo(self, rect.left + x2, rect.top + y2);
}


static void Redraw(struct clockview *self)
{
/*
  Redisplay this object.
*/
  struct clock_time *clockface;
  struct clock_options *options;
  struct rectangle rect, border;
  long min_dimension;
  struct fontdesc *myfontdesc;

  clockface = clock_ReadClock((struct clock *) clockview_GetDataObject(self));
  options = clock_GetOptions((struct clock *) clockview_GetDataObject(self));
  if (self->last_options_timestamp != options->timestamp) {
    self->last_options_timestamp = options->timestamp;
    self->need_full_update = TRUE;
  }

  clockview_GetLogicalBounds(self, &rect);
  if (self->need_full_update) {
    /* need to redraw face and hands */
    clockview_SetTransferMode(self, graphic_SOURCE);
    clockview_EraseVisualRect(self);
    min_dimension = BorderGeometry(rect.width, rect.height, options->border_width, &border);
    if (options->border_width > 0) {
      border.left += rect.left;
      border.top += rect.top;

      clockview_SetLineWidth(self, options->border_width);
      if (options->border_shape == circle) {
	clockview_DrawArc(self, &border, 0, 360);
      } else {
	clockview_DrawRect(self, &border);
      }
    }

#define FACELOOP(num, func, where, what) \
    if (num) { \
      int i; \
      for (i = 0; i < (num); ++i) { \
	(func)(self, PI/2.0 - ((double)i)/((double)(num))*2.0*PI, (where)*(options->tick_length), what, options->border_shape); \
      } \
    }

    FACELOOP(options->minor_ticks, PlotPoints, -1, 1);
    FACELOOP(options->major_ticks, PlotPoints, -2, 1);
    myfontdesc = fontdesc_Create(options->fontfamily, options->fontface, (options->tick_length*min_dimension/(options->major_ticks?150:75)));
    if (myfontdesc) clockview_SetFont(self, myfontdesc);
    FACELOOP(options->num_labels, PlotLabels, -3, options->labels[i]);

    clockview_SetTransferMode(self, graphic_XOR);
    PlotPoints(self, HOURSTORADIANS(clockface->hours), options->hours_length, options->hours_width, options->border_shape);
    PlotPoints(self, MINUTESTORADIANS(clockface->minutes), options->minutes_length, options->minutes_width, options->border_shape);
    PlotPoints(self, MINUTESTORADIANS(clockface->seconds), options->seconds_length, options->seconds_width, options->border_shape);
  } else {
    clockview_SetTransferMode(self, graphic_XOR);
    if (self->lastclockface.hours != clockface->hours) {
      /* redraw hour hand */
      PlotPoints(self, HOURSTORADIANS(self->lastclockface.hours), options->hours_length, options->hours_width, options->border_shape);
      PlotPoints(self, HOURSTORADIANS(clockface->hours), options->hours_length, options->hours_width, options->border_shape);
    }

    if (self->lastclockface.minutes != clockface->minutes) {
      /* redraw minute hand */
      PlotPoints(self, MINUTESTORADIANS(self->lastclockface.minutes), options->minutes_length, options->minutes_width, options->border_shape);
      PlotPoints(self, MINUTESTORADIANS(clockface->minutes), options->minutes_length, options->minutes_width, options->border_shape);
    }

    if (self->lastclockface.seconds != clockface->seconds) {
      /* redraw second hand */
      PlotPoints(self, MINUTESTORADIANS(self->lastclockface.seconds), options->seconds_length, options->seconds_width, options->border_shape);
      PlotPoints(self, MINUTESTORADIANS(clockface->seconds), options->seconds_length, options->seconds_width, options->border_shape);
    }
  }
  self->lastclockface.hours = clockface->hours;
  self->lastclockface.minutes = clockface->minutes;
  self->lastclockface.seconds = clockface->seconds;
  self->need_full_update = FALSE;
}


void clockview__FullUpdate(struct clockview *self, enum view_UpdateType type, long left, long top, long width, long height)
{
/*
  Do an update.
*/
  if ((type == view_FullRedraw) || (type == view_LastPartialRedraw)) {
    self->need_full_update = TRUE;
    Redraw(self);
  }
}


void clockview__Update(struct clockview *self)
{
  Redraw(self);
}


struct view * clockview__Hit(struct clockview *self, enum view_MouseAction action, long x, long y, long numclicks)
{
/*
  Handle the button event.  Currently, semantics are:
*/
  clockview_WantInputFocus(self, self);
  return((struct view *)self);
}


void clockview__Print(struct clockview *self, FILE *file, char *processor, char *finalFormat, boolean topLevel)
{
  long t;

  t = time(0);
  fprintf(file, "%s", ctime(&t));
}



/* ---- printing through a printdev (no window needed) ----
   The face is drawn at a natural 200 x 200 pixel size (80 pixels per inch),
   scaled down to fit and never up, from the same geometry as the screen
   (HandGeometry, LabelGeometry, BorderGeometry).  The screen draws the hands
   with XOR; here they are plain black strokes over the face.  The hands
   show the time of printing: SOURCE_DATE_EPOCH when it is set (so printed
   output can be reproduced exactly), else now. */

#define ClockNatural	200
#define DevPixelsPerInch   80.0

/* The same hand positions the clock object gives the screen. */
static void DevFaceTime(struct clock_time *face)
{
  time_t t;
  struct tm *the_time;
  char *e = getenv("SOURCE_DATE_EPOCH");

  t = (e != NULL && *e != '\0') ? (time_t) strtol(e, NULL, 10) : time(NULL);
  the_time = localtime(&t);
  face->seconds = the_time->tm_sec;
  face->minutes = the_time->tm_min + (the_time->tm_sec/12)/5.0;
  face->hours = (the_time->tm_hour%12) + (the_time->tm_min/12)/5.0;
}

/* Pixel (y down, in the face) to points (y up) in a box logh high, k points per pixel. */
#define DevX(px)	(k * ((double)(px) + 0.5))
#define DevY(py)	(logh - k * ((double)(py) + 0.5))

static void DevStroke(struct printdev *d, double k, double logh, double lw, long x1, long y1, long x2, long y2)
{
  printdev_SetLineWidth(d, (lw < 1.0 ? 1.0 : lw) * k);
  printdev_MoveTo(d, DevX(x1), DevY(y1));
  printdev_LineTo(d, DevX(x2), DevY(y2));
  printdev_Stroke(d);
}

static void DevFace(struct clockview *self, struct printdev *d, double logh, double k)
{
  struct clock_options *options = clock_GetOptions((struct clock *) clockview_GetDataObject(self));
  struct clock_time face;
  struct rectangle border;
  struct printfont *pf;
  long W = ClockNatural, H = ClockNatural, min_dimension;
  long x1, y1, x2, y2, size;
  int i, n;

  DevFaceTime(&face);
  printdev_Save(d);
  printdev_ClipRect(d, 0.0, logh - k * H, k * W, k * H);
  printdev_SetRGB(d, 0.0, 0.0, 0.0);
  printdev_SetDash(d, 0.0, 0.0);
  min_dimension = BorderGeometry(W, H, options->border_width, &border);
  if (options->border_width > 0) {
    double bx = DevX(border.left), by = DevY(border.top + border.height);
    double bw = k * border.width, bh = k * border.height;

    printdev_SetLineWidth(d, options->border_width * k);
    if (options->border_shape == circle)
      printdev_Ellipse(d, bx, by, bw, bh);
    else
      printdev_Rect(d, bx, by, bw, bh);
    printdev_Stroke(d);
  }

  n = options->minor_ticks;
  for (i = 0; i < n; ++i)
    if (HandGeometry(W, H, PI/2.0 - ((double)i)/((double)n)*2.0*PI, -1*options->tick_length, options->border_shape, &x1, &y1, &x2, &y2))
      DevStroke(d, k, logh, 1.0, x1, y1, x2, y2);
  n = options->major_ticks;
  for (i = 0; i < n; ++i)
    if (HandGeometry(W, H, PI/2.0 - ((double)i)/((double)n)*2.0*PI, -2*options->tick_length, options->border_shape, &x1, &y1, &x2, &y2))
      DevStroke(d, k, logh, 1.0, x1, y1, x2, y2);

  size = options->tick_length*min_dimension/(options->major_ticks?150:75);
  n = options->num_labels;
  pf = (n > 0 && size > 0) ? printfont_Lookup(options->fontfamily ? options->fontfamily : "andy", options->fontface & 3) : NULL;
  if (pf != NULL) {
    double pts = size * k;

    printdev_SetFont(d, pf, pts);
    for (i = 0; i < n; ++i)
      if (options->labels[i] != NULL && LabelGeometry(W, H, PI/2.0 - ((double)i)/((double)n)*2.0*PI, -3*options->tick_length, options->border_shape, &x1, &y1)) {
	long len = strlen(options->labels[i]);
	double w = printfont_StringWidth(pf, options->labels[i], len, pts);
	double base = DevY(y1) - (printfont_Ascent(pf, pts) - printfont_Descent(pf, pts)) / 2.0;

	printdev_ShowText(d, DevX(x1) - w / 2.0, base, options->labels[i], len);
      }
  }

  if (HandGeometry(W, H, HOURSTORADIANS(face.hours), options->hours_length, options->border_shape, &x1, &y1, &x2, &y2))
    DevStroke(d, k, logh, (double) options->hours_width, x1, y1, x2, y2);
  if (HandGeometry(W, H, MINUTESTORADIANS(face.minutes), options->minutes_length, options->border_shape, &x1, &y1, &x2, &y2))
    DevStroke(d, k, logh, (double) options->minutes_width, x1, y1, x2, y2);
  if (HandGeometry(W, H, MINUTESTORADIANS(face.seconds), options->seconds_length, options->border_shape, &x1, &y1, &x2, &y2))
    DevStroke(d, k, logh, (double) options->seconds_width, x1, y1, x2, y2);
  printdev_Restore(d);
}

void *clockview__GetDevPrintInterface(struct clockview *self, char *type)
{
  if (type != NULL && strcmp(type, "generic") == 0)
    return((void *) self);
  return(NULL);
}

/* natural size, scaled down (never up) to the width offered; no window needed */
void clockview__DesiredPrintSize(struct clockview *self, long width, long height, enum view_DSpass pass, long *dw, long *dh)
{
  double w = ClockNatural * 72.0 / DevPixelsPerInch;

  /* As on the screen the clock takes all the width it is offered; the
     square face is centred in it, natural size scaled down to fit. */
  if (width > 0) {
    *dw = width;
    if (w > (double) width)
      w = (double) width;
  } else
    *dw = (long)(w + 0.5);
  *dh = (long)(w + 0.5);
  if (*dw < 1) *dw = 1;
  if (*dh < 1) *dh = 1;
}

/* The face is centred in its box, in points, y up. */
void clockview__PrintDevRect(struct clockview *self, struct printdev *d, long logw, long logh, struct rectangle *visrect)
{
  double w = ClockNatural * 72.0 / DevPixelsPerInch, s = 1.0;

  if (logw <= 0 || logh <= 0) return;
  if ((double) logw < w) s = (double) logw / w;
  if ((double) logh < w * s) s = (double) logh / w;
  printdev_Save(d);
  printdev_Translate(d, ((double) logw - w * s) / 2.0, -((double) logh - w * s) / 2.0);
  DevFace(self, d, (double) logh, s * 72.0 / DevPixelsPerInch);
  printdev_Restore(d);
}

/* A document that is only a clock: one page, the face at the top left of
   the margin box, scaled down when the box is smaller. */
void clockview__PrintDevDoc(struct clockview *self, struct printdev *d, long pagew, long pageh)
{
  long marginw = (pagew >= 288) ? 72 : 0;	/* the text layout's margins */
  long marginh = (pageh >= 288) ? 72 : 0;
  long areaw = pagew - 2 * marginw, areah = pageh - 2 * marginh;
  long w = (long)(ClockNatural * 72.0 / DevPixelsPerInch + 0.5);
  double scale = 1.0, sy;

  if (areaw <= 0 || areah <= 0) return;
  if (w > areaw) scale = (double) areaw / (double) w;
  sy = (double) areah / (double) w;
  if (sy < scale) scale = sy;
  if (!print_NewPage(print_UsualPageNumbering)) return;
  printdev_Save(d);
  printdev_ClipRect(d, (double) marginw, (double) marginh, (double) areaw, (double) areah);
  printdev_Translate(d, (double) marginw, (double) marginh + (double) areah - scale * (double) w);
  if (scale < 1.0)
    printdev_Scale(d, scale, scale);
  clockview_PrintDevRect(self, d, w, w, NULL);
  printdev_Restore(d);
}


void clockview__PostMenus(struct clockview *self, struct menulist *ml)
{
/*
  Enable the menus for this object.
*/

  menulist_ClearChain(self->ml);
  if (ml) menulist_ChainAfterML(self->ml, ml, ml);
  super_PostMenus(self, self->ml);
}
