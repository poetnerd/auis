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
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/atk/apt/tree/RCS/treev.c,v 1.46 1993/08/03 18:43:17 rr2b Exp $";
#endif

/**  SPECIFICATION -- External Facility Suite  *********************************

TITLE	The Tree View-object

MODULE	treev.c

VERSION	1.0

NOTICE	IBM Internal Use Only

AUTHOR	TC Peters
	Information Technology Center, Carnegie-Mellon University 

DESCRIPTION
	This is the suite of Methods that support the Tree View-object.

    NB: The comment-symbol "===" indicates areas which are:
	    1 - Questionable
	    OR
	    2 - Arbitrary
	    OR
	    3 - Temporary Hacks
    Such curiosities need be resolved prior to Project Completion...


HISTORY
  02/14/88	Created (TCP)
  05/05/89	Use SetPrintStream to pass print-setttings to pseudo-view (TCP)
		Remove ForceUpdate from FullUpdate
  05/11/89	Fix overwriting of fold-box bottom line (TCP)
		Reduce Sizing of Node borders
		Change placement of captions from ..BASELINE to ..BOTTOM
		Change Check_Dimensions to use Update instead of FullUpdate
  05/24/89	Support Vertical arrangement (TCP)
  05/26/89	Switch Horizontal & Vertical terminology (TCP)
  05/30/89	Prevent dump in FinalizeObject/Destroy_Shadows (TCP)
		Fix Explode to check for exposed children -- VAX detected bug
  05/31/89	Fix changing of NodeBorder to Circle to use Set_Dimensions (TCP)
		Improve Scrolling
		Improve Background filling on Redisplay.
  06/05/89	Implement Pale Footprints (TCP)
  06/06/89	Fix Horizontal Node-connector printing (TCP)
  06/06/89	Set CurrentNode default to Root-node (TCP)
  06/23/89	Support Horizontal Explosion (TCP)
  06/28/89	Fix Folded flag setting (TCP)
		Ensure node-connectors drawn even when nodes out of sight
  06/29/89	Fix Null CurrentNodeShadow within ImplodeNode (TCP)
		Use only 1-pixel highlight border
  07/14/89	Changed treev_Hit() to call the top-level hit-handler, iff
                one exists, even if no node is hit (GW Keim)
  07/19/89	Changed the #define ViewLinked from (self->header.view.parent) to
		 (ScrollView ? ScrollView->header.view.parent : self->header.view.parent).
		 This bug caused treev graphics ops to be done even when the treev was not
		 in the viewTree; (GW Keim)
  07/25/89	Remove arg from im_ForceUpdate (TCP)
  07/26/89	Use graphic_COPY instead of graphic_OR for Pale: X oddities (TCP)
  08/24/89	Pass object-type arg to Hit-handlers (TCP)
   10/24/89	Changed the Mark_Child_Exposure call in Expose_Node_Children to 
	              be recursive. (GW Keim)
	              Changed the definition of the macro ViewLinked to check for an imPtr.

END-SPECIFICATION  ************************************************************/



#include  <andrewos.h>
#include  <graphic.ih>
#include  <observe.ih>
#include  <view.ih>
#include  <fontdesc.ih>
#include  <im.ih>
#include  <cursor.ih>
#include  <rect.h>
#include  <scroll.ih>
#include  <apt.h>
#include  <apts.ih>
#include  <aptv.ih>
#include  <tree.ih>
#include  <treev.eh>
#include  <ctype.h>
#include <atom.ih>
#include <printdev.ih>
#include <printfont.ih>
#include <print.ih>

struct node_shadow;
static int Arrange_Exploded_Tree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height);
static int Arrange_Horizontal_Exploded_SubTree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height);
static int Arrange_Horizontal_Exploded_Tree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height);
static int Arrange_Horizontal_Tree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height);
static int Arrange_Tree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height);
static int Arrange_Vertical_Exploded_SubTree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height);
static int Arrange_Vertical_Exploded_Tree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height);
static int Arrange_Vertical_Tree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height);
static int Check_Dimensions(struct treev *self, tree_type_node node);
static int Clear_Shadow(struct treev *self, struct node_shadow *shadow);
static int Destroy_Children_Shadows(struct treev *self, struct tree_node *node);
static int Destroy_Shadows(struct treev *self, struct tree_node *node);
static int Draw_Background(struct treev *self);
static int Draw_Node_Border(struct treev *self, struct node_shadow *shadow);
static int Draw_Node_Caption(struct treev *self, struct node_shadow *shadow, boolean halo);
static int Draw_Node_Connector(struct treev *self, struct node_shadow *shadow, struct node_shadow *parent_shadow);
static int Draw_Node_Title(struct treev *self, struct node_shadow *shadow);
static int Draw_Tree(struct treev *self, struct tree_node *shadow_node);
static int Dump_Trees(struct treev *self);
static int Erase_Node_Children(struct treev *self, struct tree_node *shadow_node);
static int Expose_Node_Children(struct treev *self, struct tree_node *shadow_node);
static int Fill_Area(struct treev *self, long mode, struct graphic *tile, long shape, long left, long top, long width, long height);
static int Fill_Background(struct treev *self);
static int Fill_Shadow(struct treev *self, struct node_shadow *shadow, long mode, struct graphic *tile);
static int First_Time(struct treev *self);
static int Footprint_Node_Shadow(struct treev *self, struct node_shadow *shadow);
static int Generate_Children_Shadows(struct treev *self, struct tree_node *node);
static int Generate_Shadows(struct treev *self, struct tree_node *node);
static int Hide_Node_Children(struct treev *self, struct tree_node *shadow_node);
static int Highlight_Node_Shadow(struct treev *self, struct node_shadow *shadow);
static int Initialize_Graphics(struct treev *self);
static int Mark_Child_Exposure(struct treev *self, struct tree_node *shadow_node, boolean state, boolean recursive);
static int Name_Sizing(struct treev *self, struct tree *tree, tree_type_node node, int datum);
static int Normalize_Node_Shadow(struct treev *self, struct node_shadow *shadow);
static int Normalize_Other_Nodes(struct treev *self, struct node_shadow *node_shadow);
static int Print_Node_Border(struct treev *self, struct node_shadow *shadow);
static int Print_Node_Connector(struct treev *self, struct node_shadow *shadow, struct node_shadow *parent_shadow);
static int Print_Tree(struct treev *self, struct tree_node *shadow_node);
static int Printer(struct treev *self);
static int Redisplay_Node_Children(struct treev *self, struct tree_node *shadow_node);
static int SetTreeAttribute(struct treev *self, long attribute, long value);
static int Set_Dimensions(struct treev *self);
static void Redisplay(struct treev *self);
static struct tree_node *Which_Node_Hit(struct treev *self, long x, long y);
static long Compute_Horizontal_Exploded_SubTree_Heights(struct treev *self, struct tree_node *shadow_node);
static long Compute_Vertical_Exploded_SubTree_Widths(struct treev *self, struct tree_node *shadow_node);
static struct node_shadow *Node_Shadow(struct treev *self, struct tree_node *node);
static struct node_shadow *Create_Shadow(struct treev *self);
static void Dev_Expose_Children(struct treev *real, struct tree_node *node);
static void Dev_Hide_Children(struct treev *real, struct tree_node *node);
static void Dev_Explode(struct treev *real, struct tree_node *node);
static void treev_FlipColors(struct treev *self);
static void treev_RestoreColors(struct treev *self);

int treev_debug = 0;

struct treev_instance
  {
  struct tree			 *data_object, *shadow_tree_object;
  struct view			 *(*hit_handler)();
  struct view			 *anchor;
  struct scroll			 *scroll_view;
  struct treev			 *scrolled_treev;
  struct node_shadow		 *root_node_shadow, *current_node_shadow, *prior_node_shadow;
  struct tree_node		 *current_node, *prior_node;
  struct rectangle		  bounds;
  void				(*pending_update)();
  short				  cell_height, cell_width,
				  node_width, node_height,
				  column_width, row_height,
				  max_name_width, max_name_height,
				  desired_width, desired_height,
  				  greatest_row, greatest_column;
  long				  max_peer_count, max_level_count,
				  vertical_offset, horizontal_offset,
				  pending_vertical_offset,
				  pending_horizontal_offset,
				  m_width, half_m_width, m_height;
  unsigned char			  scroll, node_border_style, node_highlight_style,
				  node_connector_style, fold, node_filigree,
				  arrangement, background_shade, node_footprint_style,
				  node_order;
  struct graphic		 *background_pattern;
  boolean			  graphics_initialized;
  char				 *node_font_name, *title_font_name, *tree_cursor_font_name;
  struct fontdesc		 *node_font, *title_font, *tree_cursor_font;
  unsigned char			  tree_cursor_byte;
  struct cursor			 *tree_cursor;
  struct graphic		 *black_tile, *dotted_tile;
  struct treev			 *dev_model;	/* headless exposure state, for printing */
  };

#define  Tree			      (self->instance->data_object)
#define  RootNode		      (tree_RootNode(Tree))
#define  NextNode(node)		      (tree_NextNode(Tree,node))
#define  CurrentNode		      (self->instance->current_node)
#define  PriorNode		      (self->instance->prior_node)
#define  TitleFontName		      (self->instance->title_font_name)
#define  TitleFont		      (self->instance->title_font)
#define  NodeFontName		      (self->instance->node_font_name)
#define  NodeFont		      (self->instance->node_font)
#define  MaxNameWidth		      (self->instance->max_name_width)
#define  MaxNameHeight		      (self->instance->max_name_height)
#define  MaxPeerCount		      (self->instance->max_peer_count)
#define  MaxLevelCount		      (self->instance->max_level_count)
#define  DesiredWidth		      (self->instance->desired_width)
#define  DesiredHeight		      (self->instance->desired_height)
#define  GraphicsInitialized	      (self->instance->graphics_initialized)

struct node_shadow		     *Next_Shadow();
tree_type_node			      Node_Shadow_Node(struct treev *self, struct tree_node *node);

#define  ShadowTree		      ((self)->instance->shadow_tree_object)
#define  ShadowRootNode		      (tree_RootNode(ShadowTree))
#define  NextShadowNode(node)	      (tree_NextNode(ShadowTree,node))
#define  ShadowNodeDatum(node)	      ((node_shadow_type)node->datum)

#define  CurrentNodeShadow	      ((self)->instance->current_node_shadow)
#define  PriorNodeShadow	      ((self)->instance->prior_node_shadow)
#define  ShadowedNode(shadow)	      ((shadow)->node)
#define  ShadowExposed(shadow)	      ((shadow)->exposed)
#define  ShadowHidden(shadow)	      ((shadow)->hidden)
#define  ShadowExploded(shadow)	      ((shadow)->exploded)
#define  ShadowFolded(shadow)	      ((shadow)->folded)
#define  ShadowChildrenExposed(shadow) ((shadow)->children_exposed)
#define  ShadowChildrenFolded(shadow)  ((shadow)->children_folded)
#define  ShadowVisible(shadow)	      ((shadow)->visible)
#define  ShadowVisage(shadow)	      ((shadow)->visage)
#define  Plain			      (0)
#define  ShadowPlain(shadow)	      (ShadowVisage(shadow) == Plain)
#define  Highlighted		      (1)
#define  ShadowHighlighted(shadow)    (ShadowVisage(shadow) == Highlighted)
#define  Footprinted		      (2)
#define  ShadowFootprinted(shadow)    (ShadowVisage(shadow) == Footprinted)
#define  ShadowSubWidth(shadow)	      ((shadow)->sub_width)
#define  ShadowSubHeight(shadow)      ((shadow)->sub_height)
#define  ShadowBounds(shadow)	      (&(shadow)->bounds)
#define  ShadowLeft(shadow)	      ((shadow)->bounds.left)
#define  SL			      (ShadowLeft(shadow))
#define  ShadowTop(shadow)	      ((shadow)->bounds.top)
#define  ST			      (ShadowTop(shadow))
#define  ShadowWidth(shadow)	      ((shadow)->bounds.width)
#define  SW			      (ShadowWidth(shadow))
#define  ShadowHeight(shadow)	      ((shadow)->bounds.height)
#define  SH			      (ShadowHeight(shadow))
#define  ShadowRight(shadow)	      ((shadow)->bounds.left+(shadow)->bounds.width)
#define  SR			      (ShadowRight(shadow))
#define  ShadowCenter(shadow)	      ((shadow)->bounds.left+(shadow)->bounds.width/2-DropShadow*2)
#define  SC			      (ShadowCenter(shadow))
#define  ShadowBottom(shadow)	      ((shadow)->bounds.top+(shadow)->bounds.height)
#define  SB			      (ShadowBottom(shadow))
#define  ShadowMiddle(shadow)	      ((shadow)->bounds.top+(shadow)->bounds.height/2)
#define  SM			      (ShadowMiddle(shadow))
#define  ShadowChildrenRowCount(shadow) ((shadow)->sub_row_count)
#define  ShadowChildrenColumnCount(shadow) ((shadow)->sub_column_count)

#define  ParentNode(node)	      ((node)->parent)
#define  ChildNode(node)	      ((node)->child)
#define  LeftNode(node)		      ((node)->left)
#define  RightNode(node)	      ((node)->right)
#define  NodeName(node)	    	      ((node)->name)
#define  NodeCaption(node)	      ((node)->caption)
#define  NodeCaptionName(node)	      (((node)->caption) ? (node)->caption : NodeName(node) )
#define  NodeTitle(node)	      ((node)->title)
#define  NodeDatum(node)	      ((node)->datum)
#define  NodeMode(node)	    	      ((node)->mode)
#define  NodeLevel(node)	      (tree_NodeLevel(Tree,node))
#define  NodeModified(node)	      ((node)->modified)

#define  NodeShadow(node)	      (Node_Shadow(self,node))
#define  NodeShadowNode(node)	      (Node_Shadow_Node(self,node))
#define  NodeHitHandler(node)	      (NodeShadow(node)->hit_handler)
#define  NodeViewObject(node)	      (NodeShadow(node)->view_object)
#define  NodeDataObject(node)	      (NodeShadow(node)->data_object)
#define  NodeExposed(node)	      (NodeShadow(node)->exposed)
#define  NodePlain(node)	      (NodeShadow(node)->visage==Plain)
#define  NodeHighlighted(node)	      (NodeShadow(node)->visage==Highlighted)
#define  NodeFootPrinted(node)	      (NodeShadow(node)->visage==FootPrinted)
#define  NodeChildrenExposed(node)    (NodeShadow(node)->children_exposed)
#define  NodeExploded(node)	      (NodeShadow(node)->exploded)
#define  NodeVisible(node)	      (NodeShadow(node)->visible)

#define  Anchor			      (self->instance->anchor)
#define  HitHandler		      (self->instance->hit_handler)
#define  Bounds			     (&self->instance->bounds)
#define  Left			      (self->instance->bounds.left)
#define  Top			      (self->instance->bounds.top)
#define  Width			      (self->instance->bounds.width)
#define  Right			      (Left+Width)
#define  Center			      (Left+Width/2)
#define  Middle			      (Top+Height/2)
#define  Height			      (self->instance->bounds.height)
#define  Bottom			      (Top+Height)

#define  CellWidth		      (self->instance->cell_width)
#define  CellHeight		      (self->instance->cell_height)
#define  ColumnWidth		      (self->instance->column_width)
#define  RowHeight		      (self->instance->row_height)
#define  MWidth			      (self->instance->m_width)
#define  MHeight		      (self->instance->m_height)
#define  HalfMWidth		      (self->instance->half_m_width)
#define  GreatestRow		      (self->instance->greatest_row)
#define  GreatestColumn		      (self->instance->greatest_column)
#define  VerticalOffset		      (self->instance->vertical_offset)
#define  HorizontalOffset	      (self->instance->horizontal_offset)
#define  PendingVerticalOffset	      (self->instance->pending_vertical_offset)
#define  PendingHorizontalOffset      (self->instance->pending_horizontal_offset)

#define  NodeWidth	    	      (self->instance->node_width)
#define  NodeHeight	    	      (self->instance->node_height)
#define  NodeBorderStyle	      (self->instance->node_border_style)
#define  NodeHighlightStyle	      (self->instance->node_highlight_style)
#define  NodeFootprintStyle	      (self->instance->node_footprint_style)
#define  NodeConnectorStyle	      (self->instance->node_connector_style)
#define  Arrangement		      (self->instance->arrangement)
#define  HorizontalArrangement	      (self->instance->arrangement == treev_Horizontal)
#define  VerticalArrangement	      (self->instance->arrangement == treev_Vertical)
#define  NodeOrder		      (self->instance->node_order)
#define  NodeOrderRowMajor	      (self->instance->node_order == treev_RowMajor)
#define  NodeOrderColumnMajor	      (self->instance->node_order == treev_ColumnMajor)
#define  NodeFiligree		      (self->instance->node_filigree)
#define  DropShadow		      (NodeFiligree & treev_DropShadow)

#define  ScrollView		      (self->instance->scroll_view)
#define  ScrolledView		      (self->instance->scrolled_treev)
#define  ViewLinked		      (treev_IsAncestor(self,treev_GetIM(self)))
#define  PendingUpdate		      (self->instance->pending_update)

#define  TreeCursor		      (self->instance->tree_cursor)
#define  TreeCursorByte		      (self->instance->tree_cursor_byte)
#define  TreeCursorFont		      (self->instance->tree_cursor_font)
#define  TreeCursorFontName	      (self->instance->tree_cursor_font_name)

#define  Scroll			      (self->instance->scroll)
#define  Fold			      (self->instance->fold)
#define  BackgroundShade	      (self->instance->background_shade)
#define  BackgroundPattern	      (self->instance->background_pattern)
#define  BackgroundWhite	      (self->instance->background_shade == 1)
#define  BackgroundNonWhite	      (self->instance->background_shade != 1)

#define  BlackTile		      (self->instance->black_tile)
#define  DottedTile		      (self->instance->dotted_tile)

#define  UpdateScrollbars	      {PendingUpdate=NULL;\
				       if(ViewLinked) treev_WantUpdate(self,self);}

typedef  struct node_shadow	     *node_shadow_type;
struct  node_shadow
  {
  struct tree_node		     *node;
  struct rectangle		      bounds;
  struct view			   *(*hit_handler)();
  struct view			     *view_object;
  struct observable		     *data_object;
  struct view			   *(*observer)();
  short				      sub_width, sub_height;
  unsigned char			      sub_row_count, sub_column_count, visage;
  unsigned			      visible	:1,
				      exposed	:1,
				      hidden	:1,
				      children_exposed	:1,
				      folded	:1,
				      children_folded	:1,
				      exploded	:1;
  };

#define  Balanced		    (view_BETWEENTOPANDBOTTOM | view_BETWEENLEFTANDRIGHT)
#define  Halo			    true
#define  NoHalo			    false

#define  max(a,b)		    (((a)>(b)) ? (a):(b))
#define  min(a,b)		    (((a)<(b)) ? (a):(b))
#define  abs(x)			    (((x)>0) ? (x):-(x))

static char *treev_fg=NULL, *treev_bg=NULL;
static long treev_fgr, treev_fgg, treev_fgb;
static long treev_bgr, treev_bgg, treev_bgb;

static void treev_FlipColors(struct treev *self)
{
    struct atom *a;
    treev_GetForegroundColor(self, &treev_fg, &treev_fgr, &treev_fgg, &treev_fgb);
    treev_GetBackgroundColor(self, &treev_bg, &treev_bgr, &treev_bgg, &treev_bgb);
    if(treev_fg) {
	a=atom_Intern(treev_fg);
	if(a) treev_fg=atom_Name(a);
	else treev_fg=NULL;
    }
    if(treev_bg) {
	a=atom_Intern(treev_bg);
	if(a) treev_bg=atom_Name(a);
	else treev_bg=NULL;
    }
    treev_SetForegroundColor(self, treev_bg, treev_bgr, treev_bgg, treev_bgb);
    treev_SetBackgroundColor(self, treev_fg, treev_fgr, treev_fgg, treev_fgb);
}

static void treev_RestoreColors(struct treev *self)
{
    treev_SetForegroundColor(self, treev_fg, treev_fgr, treev_fgg, treev_fgb);
    treev_SetBackgroundColor(self, treev_bg, treev_bgr, treev_bgg, treev_bgb);
}


struct treev * treev__Create(struct classheader *ClassID, treev_Specification *specification, struct view *anchor)
  {
  register struct treev		 *self;
  register long			  mode = NULL;
  treev_Specification		 *spec = specification;
  static boolean		  bypass_scroll = false;

  IN(treev_Create);
  self = treev_New();
  Anchor = anchor;
  while ( specification  &&  specification->attribute )
    {
    SetTreeAttribute( self, specification->attribute, specification->value );
    specification++;
    }
  if ( Scroll  &&  !bypass_scroll )
    { DEBUG(Scroll SetUp);
    if ( Scroll & treev_Left )	 mode |= scroll_LEFT;
    if ( Scroll & treev_Bottom ) mode |= scroll_BOTTOM;
    bypass_scroll = true;
    ScrolledView = treev_Create( spec, anchor );
    bypass_scroll = false;
    ScrollView = scroll_Create( ScrolledView, mode );
    scroll_SetView( ScrollView, ScrolledView );
    }
  OUT(treev_Create);
  return  self;
  }

boolean treev__InitializeObject(struct classheader *classID, struct treev *self)
  {
  register long		       status = true;

  IN(treev_InitializeObject);
  DEBUGst(RCSID,rcsid);
  self->instance = (struct treev_instance *) calloc( 1, sizeof(struct treev_instance ) );
  treev_SetDimensions( self, 150, 200 );
  treev_SetOptions( self, aptv_SuppressControl | aptv_SuppressBorder );
  DesiredWidth = DesiredHeight = 200;
  NodeFootprintStyle = treev_Pale;
  NodeOrder = treev_ColumnMajor;
  Arrangement = treev_Vertical;
  Fold = true;
BackgroundShade = 1; /*=== force to white because some clients neglect to clear */
  if ( (ShadowTree = tree_New()) == NULL )
    {
    printf( "TreeView: ShadowTree not Created\n");
    status = false;
    }
  OUT(treev_InitializeObject);
  return  status;
  }

void treev__FinalizeObject(struct classheader *classID, struct treev *self)
  {
  IN(treev_FinalizeObject );
  if ( self->instance )
    {
    if ( ScrolledView ) {
      tree_Destroy( ShadowTree );
      scroll_Destroy( ScrollView );
      ScrollView = NULL;
      treev_Destroy( ScrolledView );
    }
    else{
      Destroy_Shadows( self, RootNode );
      tree_Destroy( ShadowTree );
    }
    if ( NodeFontName )		free( NodeFontName );
    if ( TitleFontName )	free( TitleFontName );
    if ( TreeCursorFontName )	free( TreeCursorFontName );
    if ( self->instance->dev_model )  treev_Destroy( self->instance->dev_model );
    free( self->instance );
    }
  OUT(treev_FinalizeObject );
  }

void treev__SetDataObject(struct treev *self, struct dataobject *data_object)
  {
  IN(treev_SetDataObject);
  if ( self->instance->dev_model )
    { treev_Destroy( self->instance->dev_model );  self->instance->dev_model = NULL; }
  Tree = data_object;
  if ( ScrolledView )
    treev_SetDataObject( ScrolledView, data_object );
    else
    super_SetDataObject( self, data_object );
  OUT(treev_SetDataObject);
  }

long treev__SetTreeAttribute(struct treev *self, long attribute, long value)
  {
  register long		      status = ok;

  IN(treev_SetTreeAttribute);
  SetTreeAttribute( self, attribute, value );
  OUT(treev_SetTreeAttribute);
  return  status;
  }

static int SetTreeAttribute(struct treev *self, long attribute, long value)
  {
  register long		      status = ok;

  IN(SetTreeAttribute);
  if ( ScrolledView )
    status = SetTreeAttribute( ScrolledView, attribute, value );
  else
  switch ( attribute )
    {
    case  treev_nodeborderstyle:
      NodeBorderStyle = value; Set_Dimensions( self );  break;
    case  treev_nodehighlightstyle:
      NodeHighlightStyle = value;			break;
    case  treev_nodefootprintstyle:
      NodeFootprintStyle = value;			break;
    case  treev_nodeconnectorstyle:
      if ( value & treev_DogLeg )
        NodeConnectorStyle = treev_DogLeg;
        else  NodeConnectorStyle = treev_Direct;
      if ( value & treev_Fold )    Fold = true;
      if ( value & treev_NoFold )  Fold = false;
      break;
    case  treev_nodefiligree:
      NodeFiligree = value;				break;
    case  treev_scroll:
      Scroll = value;					break;
    case  treev_nodefontname:
      apts_CaptureString( (char *)value, &NodeFontName );	break;
    case  treev_hithandler:
      HitHandler = (struct view *(*)()) value;		break;
    case  treev_arrangement:
      Arrangement = value; Set_Dimensions( self );	break;
    case  treev_nodeorder:
      NodeOrder = value;				break;
    case  treev_nodewidth:
      NodeWidth = value; Set_Dimensions( self );	break;
    case  treev_nodeheight:
      NodeHeight = value; Set_Dimensions( self );	break;
    case  treev_backgroundshade:
      BackgroundShade = value;				break;
    case  treev_cursor:
      TreeCursorByte = value;
      if ( GraphicsInitialized  &&  TreeCursor )
	{
	if ( TreeCursorFont )
	  cursor_SetGlyph( TreeCursor, TreeCursorFont, TreeCursorByte );
	  else
	  cursor_SetStandard( TreeCursor, TreeCursorByte );
	}
      break;
    case  treev_cursorfontname:
      apts_CaptureString( (char *)value, &TreeCursorFontName ); break;
    default:/*===*/
	printf( "treev: Unrecognized Attribute (%ld) (Ignored)\n", attribute );
    }
  OUT(SetTreeAttribute);
  return  status;
  }

long treev__TreeAttribute(struct treev *self, long attribute)
  {
  register long		      value = NULL;

  IN(treev_TreeAttribute);
  if ( ScrolledView )
    value = treev_TreeAttribute( ScrolledView, attribute );
  else
  switch ( attribute )
    {
    case  treev_nodeborderstyle:
      value = (long) NodeBorderStyle;      break;
    case  treev_nodehighlightstyle:
      value = (long) NodeHighlightStyle;    break;
    case  treev_nodeconnectorstyle:
      value = (long) NodeConnectorStyle;    break;
    case  treev_nodefiligree:
      value = (long) NodeFiligree;	    break;
    case  treev_scroll:
      value = (long) Scroll;		    break;
    case  treev_nodefontname:
      value = (long) NodeFontName;	    break;
    case  treev_hithandler:
      value = (long) HitHandler;	    break;
    case  treev_arrangement:
      value = (long) Arrangement;	    break;
    case  treev_nodeorder:
      value = NodeOrder;		    break;
    case  treev_nodewidth:
      value = (long) NodeWidth;	    break;
    case  treev_nodeheight:
      value = (long) NodeHeight;	    break;
    case  treev_backgroundshade:
      value = (long) BackgroundShade;	    break;
    case  treev_cursor:
      value = (long) TreeCursorByte;	    break;
    case  treev_cursorfontname:
      value = (long) TreeCursorFontName;    break;
    default:/*===*/
      printf( "TreeView: Unrecognized Attribute (%ld)\n", attribute );
    }
  OUT(treev_TreeAttribute);
  return  value;
  }

void treev__SetDebug(struct treev *self, boolean state)
  {
  IN(treev_SetDebug);
  treev_debug = state;
  if ( ScrolledView )
    treev_SetDebug( ScrolledView, state );
  OUT(treev_SetDebug);
  }

struct tree_node * treev__CurrentNode(struct treev *self)
  {
  register tree_type_node      node;

  if ( (node = (self->instance->scrolled_treev) ?
	    self->instance->scrolled_treev->instance->current_node :
	    self->instance->current_node) == NULL )
    node = RootNode;
  return  node;
  }

static int Name_Sizing(struct treev *self, struct tree *tree, tree_type_node node, int datum)
  {
  long			      width, height;
  register long		      peers, level;

  IN(Name_Sizing);
  fontdesc_StringSize( NodeFont,
	treev_GetDrawable( self ), NodeCaptionName(node), &width, &height );
  if ( width > MaxNameWidth )
    MaxNameWidth = width;
  if ( (peers = tree_PeerNodeCount( Tree, node )) > MaxPeerCount )
    MaxPeerCount = peers + 1;
  if ( (level = tree_NodeLevel( Tree, node )) > MaxLevelCount )
    MaxLevelCount = level;
  OUT(Name_Sizing);
  return  NULL;
  }

static int Initialize_Graphics(struct treev *self)
  {
  char			      font_family[256];
  long			      font_type, font_size;

  IN(Initialize_Graphics);
  if ( !GraphicsInitialized  &&  Tree )
    {
    GraphicsInitialized = true;
    BlackTile = treev_BlackPattern( self );
    DottedTile = treev_GrayPattern( self, 50, 100 );
    if ( TreeCursorByte )
      {
      TreeCursor = cursor_Create( self );
      if ( TreeCursorFontName )
	{
	fontdesc_ExplodeFontName( TreeCursorFontName,
				font_family, sizeof(font_family), &font_type, &font_size );
	TreeCursorFont = fontdesc_Create( font_family, font_type, font_size );
	cursor_SetGlyph( TreeCursor, TreeCursorFont, TreeCursorByte );
	}
	else cursor_SetStandard( TreeCursor, TreeCursorByte );
      }
    fontdesc_ExplodeFontName( (NodeFontName) ? NodeFontName : "andysans10b",
				font_family, sizeof(font_family), &font_type, &font_size );
    NodeFont = fontdesc_Create( font_family, font_type, font_size );
    tree_Apply( Tree, RootNode, (long(*)())Name_Sizing, self, NULL );
    MaxNameHeight =
	fontdesc_FontSummary( NodeFont, treev_GetDrawable( self ) )->maxHeight;
    fontdesc_StringSize( NodeFont, treev_GetDrawable( self ), "M", &MWidth, &MHeight );
    MWidth = MWidth - (MWidth % 2);
    MWidth -= MWidth % 2;
    HalfMWidth = MWidth/2;
    Set_Dimensions( self );
    if ( (MaxPeerCount * ColumnWidth) > DesiredWidth )
      DesiredWidth = MaxPeerCount * ColumnWidth;
    DEBUGdt(MaxPeerCount,MaxPeerCount);  DEBUGdt(DesiredWidth,DesiredWidth);
    if ( (MaxLevelCount * RowHeight) > DesiredHeight )
      DesiredHeight = MaxLevelCount * RowHeight;
    DEBUGdt(MaxLevelCount,MaxLevelCount);  DEBUGdt(DesiredHeight,DesiredHeight);
    }
  OUT(Initialize_Graphics);
  }

static int First_Time(struct treev *self)
  {
  IN(First_Time);
  if ( RootNode )
    {
    Initialize_Graphics( self );
    Generate_Shadows( self, RootNode );
    ShadowExposed(ShadowNodeDatum(ShadowRootNode)) = true;
    ShadowVisage(ShadowNodeDatum(ShadowRootNode)) = Highlighted;
    CurrentNode = RootNode;
    CurrentNodeShadow = ShadowNodeDatum(ShadowRootNode);
    treev_ExposeNode( self, RootNode );
    }
  OUT(First_Time);
  }

static void Redisplay(struct treev *self)
  {
  PendingUpdate = NULL;
  VerticalOffset = PendingVerticalOffset;
  HorizontalOffset = PendingHorizontalOffset;
  treev_SetClippingRect( self, Bounds );
  GreatestRow = GreatestColumn = 0;
  Arrange_Tree( self, ShadowRootNode, Left, Top, Width, Height );
  Fill_Background( self );
  Draw_Tree( self, ShadowRootNode );
  }

static int Set_Dimensions(struct treev *self)
  {
  IN(Set_Dimensions);
  PendingHorizontalOffset = 0;
  PendingVerticalOffset = 0;		
  if ( NodeWidth )
    CellWidth = NodeWidth;
    else
    CellWidth = MaxNameWidth + MWidth;
  CellWidth -= CellWidth % 2;
  ColumnWidth = CellWidth + HalfMWidth;
  if ( ! VerticalArrangement )
    ColumnWidth += HalfMWidth;
  if ( NodeHeight )
    CellHeight = NodeHeight;
    else
    CellHeight = MaxNameHeight + MWidth;
  CellHeight -= CellHeight % 2;
  if ( NodeBorderStyle == treev_Circle )
      CellHeight = CellWidth;
  RowHeight = CellHeight + MWidth;
  if ( ! VerticalArrangement )
    RowHeight -= HalfMWidth;
  OUT(Set_Dimensions);
  }

static int Check_Dimensions(struct treev *self, tree_type_node node)
  {
  long			      width, height;
  register struct tree_node  *peer;

  IN(Check_Dimensions);
  fontdesc_StringSize( NodeFont,
	treev_GetDrawable( self ), NodeCaptionName(node), &width, &height );
  if ( width > MaxNameWidth )
    {
    MaxNameWidth = width;
    Set_Dimensions( self );
    PendingUpdate = Redisplay;
    treev_WantUpdate( self, self );
    }
  if ( peer = ChildNode(node) )
    {
    while( peer )
      {
      Check_Dimensions( self, peer );
      peer = RightNode(peer);
      }
    }
  OUT(Check_Dimensions);
  }

enum view_DSattributes
treev__DesiredSize( self, given_width, given_height,
		      pass, desired_width, desired_height )
  register struct treev		  *self;
  register long			   given_width, given_height;
  register enum view_DSpass	   pass;
  register long			  *desired_width, *desired_height;
  {
  register enum view_DSattributes  result = view_WidthFlexible |
					       view_HeightFlexible;

  IN(treev_DesiredSize);
  if ( ScrolledView )
    result = treev_DesiredSize( ScrolledView, given_width, given_height,
		      pass, desired_width, desired_height );
    else
    {
    DEBUGdt(Given Width,given_width);  DEBUGdt(Given Height,given_height);
    DEBUGdt(Pass, pass);
    *desired_width  = ((DesiredWidth > given_width) ? DesiredWidth : given_width);
    *desired_height = DesiredHeight;
    DEBUGdt(Desired Width,*desired_width);  DEBUGdt(Desired Height,*desired_height);
    DEBUGxt(Result-code,result);
    }
  OUT(treev_DesiredSize);
  return result;
  }

void treev__FullUpdate(struct treev *self, enum view_UpdateType type, long left, long top, long width, long height)
  {
  IN(treev_FullUpdate);
  if ( Tree  &&  (type == view_FullRedraw || type == view_LastPartialRedraw) )
    {
    if ( ScrollView )
      { DEBUG(Use Scrolled View);
      scroll_InsertViewSize( ScrollView, self, left, top, width, height );
      scroll_FullUpdate( ScrollView, type, left, top, width, height );
      DEBUG(Back from Pseudo Update);
      }
    else
    { DEBUG(Use Real View);
    PendingUpdate = NULL;
    VerticalOffset = PendingVerticalOffset;
    HorizontalOffset = PendingHorizontalOffset;
    super_FullUpdate( self, type, left, top, width, height );
    if ( ! treev_BypassUpdate(self) )
      { DEBUG(Not Bypassed);
      GreatestRow = GreatestColumn = 0;
      treev_GetLogicalBounds(self, Bounds);
      treev_SetClippingRect( self, Bounds );
      BackgroundPattern = treev_WhitePattern( self );
      Fill_Background( self );
      if ( ShadowRootNode  &&  ShadowExposed(ShadowNodeDatum(ShadowRootNode)) )
        {
        Arrange_Tree( self, ShadowRootNode, Left, Top, Width, Height );
        Draw_Tree( self, ShadowRootNode );
        }
        else
        { DEBUG(First Time);
	First_Time( self );
	}
      if ( TreeCursor )
        treev_PostCursor( self, Bounds, TreeCursor );
      }
    }
    }
  OUT(treev_FullUpdate);
  }

static int Erase_Node_Children(struct treev *self, struct tree_node *shadow_node)
  {
  register struct tree_node  *shadow_peer;

  IN(Erase_Node_Children);
  shadow_peer = ChildNode(shadow_node);
  while ( shadow_peer )
    {
    if ( ShadowChildrenExposed(ShadowNodeDatum(shadow_peer)) )
      Erase_Node_Children( self, shadow_peer );
    shadow_peer = RightNode(shadow_peer);
    }
  GreatestRow -= ShadowChildrenRowCount(ShadowNodeDatum(shadow_node));
  if ( GreatestRow <= 0 )    GreatestRow = 1;
  GreatestColumn -= ShadowChildrenColumnCount(ShadowNodeDatum(shadow_node));
  if ( GreatestColumn <= 0 )  GreatestColumn = 1;
  OUT(Erase_Node_Children);
  }

static int Redisplay_Node_Children(struct treev *self, struct tree_node *shadow_node)
  {
  register struct tree_node  *shadow_peer;

  IN(Redisplay_Node_Children);
    if(shadow_node) {
      Draw_Background( self );
      if( ChildNode(shadow_node) ) {
          VerticalOffset = PendingVerticalOffset;
          HorizontalOffset = PendingHorizontalOffset;
	  if( VerticalArrangement )
	      Arrange_Vertical_Tree( self, ChildNode(shadow_node),
				    Left, Top + GreatestRow * RowHeight, Width, Height );
	  else
	      Arrange_Horizontal_Tree( self, ChildNode(shadow_node),
				      Left + GreatestColumn * ColumnWidth, Top, Width, Height );
	  Draw_Tree( self, ChildNode(shadow_node) );
      }
  }
  else {
      CurrentNode = NULL;
      GreatestColumn = GreatestRow = 0;
      Draw_Background(self);
  }
  OUT(Redisplay_Node_Children);
  }

void treev__ObservedChanged(struct treev *self, struct observable *changed, long change)
  {
  register tree_type_node     parent, tmp_parent, node;
  register node_shadow_type   shadow;

  IN(treev_ObservedChanged);
  if ( ScrolledView )
    treev_ObservedChanged( ScrolledView, changed, change );
  else
  {
  DEBUGdt(Notification Code,tree_NotificationCode(Tree));
  if ( node = tree_NotificationNode(Tree) )
    {
    boolean inExplosion = FALSE;

    DEBUGst(Notification Node,NodeName(node));
    tmp_parent = parent = ParentNode(node);
    while(tmp_parent)
	if(NodeExploded(tmp_parent)) {
	    inExplosion = TRUE;
	    break;
	}
	else tmp_parent = ParentNode(tmp_parent);
    switch ( tree_NotificationCode( Tree ) )
      {
      case  tree_NodeCreated:	    DEBUG(NodeCreated);
      case  tree_NodeHooked:	    DEBUG(NodeHooked);
	Generate_Shadows( self, node );
	if ( parent ) {
	    if(inExplosion) {
		ShadowExposed(NodeShadow(node)) = true;
		treev_FullUpdate(self,view_FullRedraw,0,0,Width,Height);
	    }
	    else {
		Check_Dimensions( self, node );
		treev_ExposeNodeChildren( self, parent );
	    }
	  }
	  else
	  {
	  Initialize_Graphics( self );
          CurrentNode = node;
          CurrentNodeShadow = NodeShadow(node);
          ShadowExposed(CurrentNodeShadow) = true;
	  Check_Dimensions( self, node );
	  treev_ExposeNode( self, node );
	  treev_HighlightNode( self, node );
	  treev_ExposeNodeChildren( self, node );
	  }
        break;
      case  tree_NodeDestroyed:	    DEBUG(NodeDestroyed);
      case  tree_NodeUnhooked:	    DEBUG(NodeUnhooked);
	  if(parent) {
	      if(treev_NodeHighlighted(self,node)) {
	        treev_NormalizeNode(self,node);
		if(CurrentNode = parent) {
   	          CurrentNodeShadow = NodeShadow(CurrentNode);
		  treev_HighlightNode(self,parent);
		}
	      }
	      if(!inExplosion)
		  Erase_Node_Children(self,NodeShadowNode(parent));
	  }
	  Destroy_Shadows(self,node);
	  if(inExplosion)
	      treev_FullUpdate(self,view_FullRedraw,0,0,Width,Height);
	  else
	      Redisplay_Node_Children(self,parent ? NodeShadowNode(parent) : NULL);
	  if(parent && !LeftNode(node) && !RightNode(node)) {
	    ShadowChildrenExposed(ShadowNodeDatum(NodeShadowNode(parent))) = false;
	    ShadowChildrenRowCount(ShadowNodeDatum(NodeShadowNode(parent))) = 0;
	  }
	  break;
      case  tree_NodeChildrenCreated:    DEBUG(NodeChildrenCreated);
	Check_Dimensions( self, node );
	Generate_Children_Shadows( self, node );
	treev_ExposeNodeChildren( self, node );
	break;
      case  tree_NodeChildrenDestroyed:	DEBUG(NodeChildrenDestroyed);
	treev_HideNodeChildren( self, node );
	Destroy_Children_Shadows( self, node );
	break;
      case  tree_NodeNameChanged:	DEBUG(NodeNameChanged);
      case  tree_NodeCaptionChanged:	DEBUG(NodeCaptionChanged);
	Check_Dimensions( self, node );
	shadow = NodeShadow(node);
	Clear_Shadow( self, shadow );
	treev_SetTransferMode( self, graphic_COPY );
	Draw_Node_Caption( self, shadow, NoHalo );
	if ( ShadowHighlighted(shadow) )
	  Highlight_Node_Shadow( self, shadow );
	else
	if ( ShadowFootprinted(shadow) )
          Footprint_Node_Shadow( self, shadow );
	break;
      case  tree_NodeTitleChanged:	DEBUG(NodeTitleChanged);
	Check_Dimensions( self, node );
    	shadow = NodeShadow(node);
	Clear_Shadow( self, shadow );
	treev_SetTransferMode( self, graphic_COPY );
	Draw_Node_Title( self, shadow );
	if ( ShadowHighlighted(shadow) )
	  Highlight_Node_Shadow( self, shadow );
	else
	if ( ShadowFootprinted(shadow) )
          Footprint_Node_Shadow( self, shadow );
	break;
      default:
/*===*/ printf( "TreeView: Unknown Notification-type (%d)\n",
		    tree_NotificationCode( Tree ));
      }
    UpdateScrollbars;
    }
    else
/*===*/ printf( "TreeView: Null Notification-node\n" );
  }
  OUT(treev_ObservedChanged);
  }

void treev__Update(struct treev *self)
  {
  IN(treev_Update);
  if ( ViewLinked && PendingUpdate )
    {
    PendingUpdate( self );
    }
  OUT(treev_Update);
  }

void treev__SetHitHandler(struct treev *self, procedure handler, struct view *anchor)
  {
  IN(treev_SetHitHandler);
  HitHandler = (struct view *(*)()) handler;
  Anchor = anchor;
  OUT(treev_SetHitHandler);
  }

static struct tree_node * Which_Node_Hit(struct treev *self, long x, long y)
  {
  register struct tree_node   *node = NULL, *shadow_node;
  register node_shadow_type    shadow;

  IN(Which_Node_Hit);
  shadow_node = ShadowRootNode;
  while ( shadow_node )
    {
    shadow = ShadowNodeDatum(shadow_node);
    if ( ShadowExposed(shadow)  &&
	 x >= SL   &&  y >= ST  &&  x <= SR  &&  y <= SB )
      {
      CurrentNode = node = ShadowedNode(CurrentNodeShadow = shadow);
      break;
      }
    shadow_node = NextShadowNode(shadow_node);
    }
  OUT(Which_Node_Hit);
  return  node;
  }

struct view * treev__Hit(struct treev *self, enum view_MouseAction action, long x, long y, long clicks)
  {
  register struct tree_node	  *node = NULL;
  register struct view		  *hit;

  IN(treev_Hit );
  if ( ScrollView )
    hit = scroll_Hit( ScrollView, action, x, y, clicks );
  else
  if ( (hit = super_Hit( self, action, x, y, clicks )) == NULL )
    {
    hit = (struct view *) self;
    if ( node = Which_Node_Hit( self, x, y ) )
    { DEBUGst(Node Name,NodeName(node));
    if ( NodeHitHandler(node) )
      { DEBUG(Specific Node HitHandler Found);
      (NodeHitHandler(node))
		( Anchor, self, node, treev_NodeObject, action, x, y, clicks );
      }
      else
      { DEBUG(No Specific Node Hit Handler Found);
      if ( NodeViewObject(node) )
	{ DEBUG(Viewer Node Hit Handler Found);
	Normalize_Other_Nodes( self, node );
	hit = view_Hit( NodeViewObject(node), action,
			view_EnclosedXToLocalX( NodeViewObject(node), x ),
			view_EnclosedYToLocalY( NodeViewObject(node), y ), clicks );
	}
	else
        if ( HitHandler )
	  { DEBUG(General Node Hit Handler Found);
	  (HitHandler)( Anchor, self, node, treev_NodeObject, action, x, y, clicks );
	  }
	  else
	  { DEBUG(No Node Hit Handler Found);
	  if ( node != PriorNode )
	    {
	    PriorNode = node;
	    treev_HighlightNode( self, node );
	    treev_ExposeNodeChildren( self, node );
	    }
	  }
      }
    }
    else { DEBUG(No Node Hit);
    if ( HitHandler )
      { DEBUG(General Node Hit Handler Found);
      (HitHandler)( Anchor, self, node, NULL, action, x, y, clicks );
      }
    }
    }
  OUT(treev_Hit );
  return  hit;
  }

static int Fill_Area(struct treev *self, long mode, struct graphic *tile, long shape, long left, long top, long width, long height)
  {
  register long		      current_mode;

  IN(Fill_Area);
  if ( (current_mode = treev_GetTransferMode( self )) != mode )
    treev_SetTransferMode( self, mode );
  switch ( shape )
    {
    case  treev_Rectangle:
      treev_FillRectSize( self, left, top, width, height, tile );
      break;
    case  treev_Oval:
    case  treev_Circle:
      treev_FillOvalSize( self, left, top, width, height, tile );
      break;
    case  treev_RoundAngle:
      treev_FillRRectSize( self, left, top, width, height, 10, 10, tile );
      break;
    case  treev_Folder:
      treev_FillRectSize( self, left, top+5, width+1, height-4, tile );
      treev_FillTrapezoid( self, left+4, top, width/3-5,
				       left, top+4, width/3+5, tile );
      break;
    }
  im_ForceUpdate();
  if ( current_mode != mode )
    treev_SetTransferMode( self, current_mode );
  OUT(Fill_Area);
  }

static int Fill_Shadow(struct treev *self, struct node_shadow *shadow, long mode, struct graphic *tile)
  {
  register long		       offset = DropShadow * 2;
  
  IN(Fill_Shadow);
  Fill_Area( self, mode, tile, NodeBorderStyle,
	SL+2, ST+2, (SW-3) - offset, (SH-3) - offset );
  OUT(Fill_Shadow);
  }

static int Clear_Shadow(struct treev *self, struct node_shadow *shadow)
  {
  register long			 offset = DropShadow * 2;
  
  IN(Clear_Shadow);
  treev_FlipColors(self);
  Fill_Area( self, graphic_COPY, NULL, NodeBorderStyle,
	    SL+1, ST+1, (SW-1) - offset, (SH-1) - offset );
  treev_RestoreColors(self);
  OUT(Clear_Shadow);
  }

void treev__HighlightNode(struct treev *self, struct tree_node *node)
  {
  register struct node_shadow *shadow;

  IN(treev_HighlightNode);
  if ( ScrolledView )
    treev_HighlightNode( ScrolledView, node );
  else
  if ( node  &&  !ShadowHighlighted(shadow = NodeShadow(node)) )
    {
    if ( ShadowFootprinted(shadow) )
      Normalize_Node_Shadow( self, shadow );
    Highlight_Node_Shadow( self, shadow );
    Normalize_Other_Nodes( self, shadow );
    }
  OUT(treev_HighlightNode);
  }

boolean treev__NodeHighlighted(struct treev *self, struct tree_node *node)
  {
  if ( ScrolledView )
    return  treev_NodeHighlighted( ScrolledView, node );
    else  if ( node )
      return  NodeHighlighted(node);
      else  return false;
  }

static int Normalize_Other_Nodes(struct treev *self, struct node_shadow *node_shadow)
  {
  register struct tree_node	*shadow_node, *given_node;
  register struct node_shadow	*shadow;

  IN(Normalize_Other_Nodes);
  given_node = ShadowedNode(node_shadow);
  shadow_node = ShadowRootNode;
  while ( shadow_node )
    { DEBUGst(Node Name,NodeName(ShadowedNode(ShadowNodeDatum(shadow_node))));
    shadow = ShadowNodeDatum(shadow_node);
    if ( shadow != node_shadow  &&  ! ShadowPlain(shadow)  &&
	  ! tree_NodeAncestor( Tree, ShadowedNode(shadow), given_node ) )
      Normalize_Node_Shadow( self, shadow );
    shadow_node = NextShadowNode(shadow_node);
    }
  shadow_node = NodeShadowNode(ShadowedNode(node_shadow));
  while ( shadow_node )
    { DEBUGst(Node Name,NodeName(ShadowedNode(ShadowNodeDatum(shadow_node))));
    if ( ParentNode(shadow_node) )
      { DEBUGst(Parent Node Name,
	NodeName(ParentNode(ShadowedNode(ShadowNodeDatum(shadow_node)))));
      shadow = ShadowNodeDatum(ParentNode(shadow_node));
      if ( ! ShadowFootprinted(shadow) )
	{
	if ( ! ShadowPlain(shadow) )
          Normalize_Node_Shadow( self, shadow );
        Footprint_Node_Shadow( self, shadow );
	}
      }
    shadow_node = ParentNode(shadow_node);
    }
  OUT(Normalize_Other_Nodes);
  }

void treev__NormalizeNode(struct treev *self, struct tree_node *node)
  {
  register struct node_shadow	 *shadow;

  IN(treev_NormalizeNode);
  if ( ScrolledView )
    treev_NormalizeNode( ScrolledView, node );
  else
  if ( node  &&  ! ShadowPlain(shadow = NodeShadow(node)) )
    Normalize_Node_Shadow( self, shadow );
  OUT(treev_NormalizeNode);
  }

static int Normalize_Node_Shadow(struct treev *self, struct node_shadow *shadow)
  {
  register unsigned char       style = NULL;

  IN(Normalize_Node_Shadow);
  if ( ShadowExposed(shadow) )
    {
    if ( ShadowHighlighted(shadow) )
      style = NodeHighlightStyle;
    if ( ShadowFootprinted(shadow) )
      style = NodeFootprintStyle;
    DEBUGdt(Style,style);
    switch ( style )
      {
      case  treev_Invert:
        Fill_Shadow( self, shadow, graphic_INVERT, NULL );
	break;
      case  treev_Pale:
	Clear_Shadow( self, shadow );
	Draw_Node_Title( self, shadow );
	Draw_Node_Caption( self, shadow, NoHalo );
	break;
      case  treev_Border:

	break;
      case  treev_Bold:

	break;
      case  treev_Italic:

	break;
      default: ; /* (Neither Highlighted nor Footprinted) */
      }
    }
  ShadowVisage(shadow) = Plain;
  OUT(Normalize_Node_Shadow);
  }

static int Highlight_Node_Shadow(struct treev *self, struct node_shadow *shadow)
  {
  IN(Highlight_Node_Shadow);
  if ( ShadowExposed(shadow) )
    { DEBUGdt(NodeHighlightStyle,NodeHighlightStyle);
    switch ( NodeHighlightStyle )
      {
      case  treev_Invert:
        Fill_Shadow( self, shadow, graphic_INVERT, NULL );
	break;
      case  treev_Pale:
	Fill_Shadow( self, shadow, graphic_COPY, DottedTile );
	Draw_Node_Title( self, shadow );
	Draw_Node_Caption( self, shadow, Halo );
	break;
      case  treev_Border:

	break;
      case  treev_Bold:

	break;
      case  treev_Italic:

	break;
      }
    }
  ShadowVisage(shadow) = Highlighted;
  OUT(Highlight_Node_Shadow);
  }

static int Footprint_Node_Shadow(struct treev *self, struct node_shadow *shadow)
  {
  IN(Footprint_Node_Shadow);
  if ( ShadowExposed(shadow) )
    { DEBUGdt(NodeFootprintStyle,NodeFootprintStyle);
    switch ( NodeFootprintStyle )
      {
      case  treev_Invert:
        Fill_Shadow( self, shadow, graphic_INVERT, NULL );
	break;
      case  treev_Pale:
	Fill_Shadow( self, shadow, graphic_COPY, DottedTile );
	Draw_Node_Title( self, shadow );
	Draw_Node_Caption( self, shadow, Halo );
	break;
      case  treev_Border:

	break;
      case  treev_Bold:

	break;
      case  treev_Italic:

	break;
      }
    }
  ShadowVisage(shadow) = Footprinted;
  OUT(Footprint_Node_Shadow);
  }

void treev__HighlightNodeCaption(struct treev *self, struct tree_node *node)
  {
  IN(treev_HighlightNodeCaption);
  if ( node  &&  ! NodeViewObject(node) )
    {
/*===*/
    }
  OUT(treev_HighlightNodeCaption);
  }

boolean treev__NodeCaptionHighlighted(struct treev *self, struct tree_node *node)
  {
  if ( node  &&  ! NodeViewObject(node) )
    {
/*===*/
    }
return false;
  }

void treev__NormalizeNodeCaption(struct treev *self, struct tree_node *node)
  {
  IN(treev_NormalizeNodeCaption);
  if ( node  &&  ! NodeViewObject(node) )
    {
/*===*/
    }
  OUT(treev_NormalizeNodeCaption);
  }

void treev__HideNodeChildren(struct treev *self, struct tree_node *node)
  {
  register struct tree_node  *shadow_node;

  IN(treev_HideNodeChildren);
  if ( ScrolledView )
    treev_HideNodeChildren( ScrolledView, node );
  else
  if ( node  &&  !GraphicsInitialized )
    Dev_Hide_Children( self, node );
  else
  if ( node  &&  ChildNode(node)  &&
       (shadow_node = NodeShadowNode(node))  &&
	  ShadowChildrenExposed(ShadowNodeDatum(shadow_node)) )
    {
    Hide_Node_Children( self, shadow_node );
    Draw_Background( self );
    UpdateScrollbars;
    }
  OUT(treev_HideNodeChildren);
  }

static int Hide_Node_Children(struct treev *self, struct tree_node *shadow_node)
  {
  register struct tree_node  *shadow_peer;

  IN(Hide_Node_Children);
  shadow_peer = ChildNode(shadow_node);
  while ( shadow_peer )
    {
    if ( ShadowChildrenExposed(ShadowNodeDatum(shadow_peer)) )
      Hide_Node_Children( self, shadow_peer );
    shadow_peer = RightNode(shadow_peer);
    }
  GreatestRow -= ShadowChildrenRowCount(ShadowNodeDatum(shadow_node));
  if ( GreatestRow <= 0 )    GreatestRow = 1;
  GreatestColumn -= ShadowChildrenColumnCount(ShadowNodeDatum(shadow_node));
  if ( GreatestColumn <= 0 )  GreatestColumn = 1;
  Mark_Child_Exposure( self, shadow_node, false, false );
  OUT(Hide_Node_Children);
  }

void treev__ExposeNodeChildren(struct treev *self, struct tree_node *node)
  {
  IN(treev_ExposeNodeChildren);
  if ( ScrolledView )
    treev_ExposeNodeChildren( ScrolledView, node );
  else
  if ( node  &&  !GraphicsInitialized )
    Dev_Expose_Children( self, node );
  else
  if ( node )
    {
    Expose_Node_Children( self, NodeShadowNode(node) );
    UpdateScrollbars;
    }
  OUT(treev_ExposeNodeChildren);
  }

static int Expose_Node_Children(struct treev *self, struct tree_node *shadow_node)
  {
  register struct tree_node  *shadow_peer;

  IN(Expose_Node_Children);
  if ( ParentNode(shadow_node) )
    {
    shadow_peer = ChildNode(ParentNode(shadow_node));
    while ( shadow_peer )
      {
      if ( ShadowChildrenExposed(ShadowNodeDatum(shadow_peer)) )
        Hide_Node_Children( self, shadow_peer );
      shadow_peer = RightNode(shadow_peer);
      }
    }
    else  Hide_Node_Children( self, ShadowRootNode );
  Draw_Background( self );
  if ( ChildNode(shadow_node) )
    {
    Mark_Child_Exposure( self, shadow_node, true, false );
    VerticalOffset = PendingVerticalOffset;
    HorizontalOffset = PendingHorizontalOffset;
    if ( VerticalArrangement )
      Arrange_Vertical_Tree( self, ChildNode(shadow_node),
	    Left, Top + GreatestRow * RowHeight, Width, Height );
      else
      Arrange_Horizontal_Tree( self, ChildNode(shadow_node),
	    Left + GreatestColumn * ColumnWidth, Top, Width, Height );
    Draw_Tree( self, ChildNode(shadow_node) );
    }
  OUT(Expose_Node_Children);
  }

boolean treev__NodeChildrenExposed(struct treev *self, struct tree_node *node)
  {
  if ( ScrolledView )
    return  treev_NodeChildrenExposed( ScrolledView, node );
    else  if ( node )
      return  NodeChildrenExposed(node);
      else  return false;
  }

void treev__HideNode(struct treev *self, struct tree_node *node)
  {
  register struct tree_node  *shadow_node;
  register struct tree_node  *parent;

  IN(treev_HideNode);
  if ( ScrolledView )
    treev_HideNode( ScrolledView, node );
  else
    {
    if ( node )
      {
      parent = ParentNode(node);
      if ( treev_NodeHighlighted( self, node ) )
	{
	treev_NormalizeNode( self, node );
	if ( CurrentNode = parent )
	  {
	  CurrentNodeShadow = NodeShadow(CurrentNode);
	  treev_HighlightNode( self, parent );
	  }
	}
      if ( parent )
	{
        if ( shadow_node = NodeShadowNode(parent) )
	  {
	  Hide_Node_Children( self, shadow_node );
	  Expose_Node_Children( self, shadow_node );
	  }
	}
	else
          if ( shadow_node = NodeShadowNode(node) )
	  {
	  Hide_Node_Children( self, shadow_node );
	  GreatestRow = GreatestColumn = 0;
	  Mark_Child_Exposure( self, shadow_node, false, false );
	  }
      ShadowHidden(NodeShadow(node)) = true;
      Draw_Background( self );
      }
    }
  OUT(treev_HideNode);
  }

void treev__ExposeNode(struct treev *self, struct tree_node *node)
  {
  register struct tree_node  *parent;
  register struct tree_node  *shadow_node;

  IN(treev_ExposeNode);
  if ( ScrolledView )
    treev_ExposeNode( ScrolledView, node );
  else
    {
    if ( node  &&  GraphicsInitialized )
      {
      ShadowHidden(NodeShadow(node)) = false;
      if ( parent = ParentNode(node) )
        {
/*===
need to expose any parents not now exposed, down to node itself
might need to have parent hide its children, then expose them.
*/
        }
        else
        {
        shadow_node = NodeShadowNode(node);
        Mark_Child_Exposure( self, shadow_node, true, false );
        VerticalOffset = PendingVerticalOffset;
        HorizontalOffset = PendingHorizontalOffset;
	if ( VerticalArrangement )
          Arrange_Vertical_Tree( self, shadow_node,
	    Left, Top + GreatestRow * RowHeight, Width, Height );
	  else
          Arrange_Horizontal_Tree( self, shadow_node,
	    Left + GreatestColumn * ColumnWidth, Top, Width, Height );
        Draw_Tree( self, shadow_node );
        }
      }
    }
  OUT(treev_ExposeNode);
  }

boolean treev__NodeExposed(struct treev *self, struct tree_node *node)
  {
  if ( ScrolledView )
    return  treev_NodeExposed( ScrolledView, node );
    else  if ( node )
      return  NodeExposed(node);
      else  return false;
  }

void treev__ExplodeNode(struct treev *self, struct tree_node *node)
  {
  register struct tree_node  *shadow_node;

  IN(treev_ExplodeNode);
  if ( ScrolledView )
    treev_ExplodeNode( ScrolledView, node );
  else  if ( node  &&  !GraphicsInitialized )
    Dev_Explode( self, node );
  else  if ( node )
    {
    treev_HideNodeChildren( self, node );
    shadow_node = NodeShadowNode(node);
    VerticalOffset = PendingVerticalOffset;
    HorizontalOffset = PendingHorizontalOffset;
    Mark_Child_Exposure( self, shadow_node, true, true );
    Arrange_Exploded_Tree( self, shadow_node, Left + GreatestColumn * ColumnWidth,
			    Top + GreatestRow * RowHeight, Width, Height  );
    Draw_Tree( self, shadow_node );
    }
  OUT(treev_ExplodeNode);
  }

void treev__ImplodeNode(struct treev *self, struct tree_node *node)
  {
  IN(treev_ImplodeNode);
  if ( ScrolledView )
    treev_ImplodeNode( ScrolledView, node );
  else  if ( node  &&  !GraphicsInitialized )
    Dev_Expose_Children( self, node );
  else  if ( node )
    {
    treev_ExposeNodeChildren( self, node );
    CurrentNode = node;
    CurrentNodeShadow = NodeShadow(node);
    }
  OUT(treev_ImplodeNode);
  }

boolean treev__NodeExploded(struct treev *self, struct tree_node *node)
  {
  if ( ScrolledView )
    return  treev_NodeExploded( ScrolledView, node );
    else  if ( node )
      return  NodeExploded(node);
      else  return false;
  }

static int Printer(struct treev *self)
  {
  IN(Printer);
  treev_SetPrintOrigin( self, Left, Top );
  treev_SetPrintFont( self, NodeFontName );
  Print_Tree( self, ShadowRootNode );
  OUT(Printer);
  }

static int Print_Tree(struct treev *self, struct tree_node *shadow_node)
  {
  register struct node_shadow *shadow, *parent_shadow = NULL;
  register struct tree_node   *shadow_parent, *shadow_peer;
  register long		       L, T, R, B;
  register boolean	       folded = false;

  IN(Print_Tree);
  if(shadow_node) {
      L = T = 99999; R = B = 0;
      shadow_peer = shadow_node;
      if ( shadow_parent = ParentNode(shadow_node) )
	  parent_shadow = ShadowNodeDatum(shadow_parent);
      while ( shadow_peer )
      {
	  shadow = ShadowNodeDatum(shadow_peer);
	  DEBUGst(Node Name,NodeName(ShadowedNode(shadow)));
	  if ( ShadowExposed(shadow)  &&  ShadowTop(shadow) < Bottom )
	  { DEBUG(Exposed);
	  Print_Node_Border( self, shadow );
	  treev_PrintString( self, SC, SM /*===*/-1,
			    NodeCaptionName(ShadowedNode(shadow)), 0 );
	  if ( folded = ShadowFolded(shadow) )
	  {
	      if ( SL < L )  L = SL - HalfMWidth;
	      if ( ST < T )  T = ST - HalfMWidth;
	      if ( SR > R )  R = SR + HalfMWidth;
	      if ( SB > B )  B = SB + HalfMWidth;
	  }
	  else
	      if ( parent_shadow )
		  Print_Node_Connector( self, shadow, parent_shadow );
	  if ( ShadowChildrenExposed(shadow) )
	      Print_Tree( self, ChildNode(shadow_peer) );
	  }
	  shadow_peer = RightNode(shadow_peer);
      }
      if ( folded )
      {
	  treev_PrintBox( self, L+1, T+1, R-L-2, B-T-2, 0 );
	  treev_PrintBox( self, L+2, T+2, R-L-4, B-T-4, 0 );
	  if ( parent_shadow  &&  !ShadowFolded(shadow) )
	  {
	      treev_PrintLine( self, SC, T, SC, SB+1 );
	  }
      }
  }
  OUT(Print_Tree);
  }

static int Print_Node_Border(struct treev *self, struct node_shadow *shadow)
  {
  IN(Print_Node_Border);
  switch ( NodeBorderStyle )
    {
    case  treev_Rectangle:
      if ( DropShadow )
        { DEBUG(DropShadow);
        treev_PrintBox( self, SL, ST, SW-1, SH-1, 0 );
/*===suppress until Leaf attribute intriduced
	if ( ChildNode(ShadowedNode(shadow)) )
===*/
	  {
          treev_PrintLine( self, SR-1, ST+2, SR-1, SB-1 );
          treev_PrintLine( self, SR-1, SB-1, SL+2, SB-1 );
          treev_PrintLine( self, SR, ST+2, SR, SB );
          treev_PrintLine( self, SR, SB, SL+2, SB );
	  }
        }
        else
        treev_PrintBox( self, SL, ST, SW, SH, 0 );
      break;
    case  treev_Circle:
      treev_PrintCircle( self, SC, SM, SH/2 );
      break;
    case  treev_Oval:
/*===*/
      break;
    case  treev_RoundAngle:
      treev_PrintRoundBox( self, SL, ST, SW, SH, 0 );
      break;
    case  treev_Folder:
/*===*/
      break;
    }
  OUT(Print_Node_Border);
  }

static int Print_Node_Connector(struct treev *self, struct node_shadow *shadow, struct node_shadow *parent_shadow)
  {
  IN(Print_Node_Connector);
  if ( !ShadowFolded(shadow)  &&  !ShadowFolded(parent_shadow) )
    { DEBUG(Connect to Parent);
    if ( VerticalArrangement )
      treev_PrintMoveTo( self, SC, ST );
      else
      treev_PrintMoveTo( self, SL, SM );
    switch ( NodeConnectorStyle )
      {
      case  treev_Direct:
	if ( VerticalArrangement )
	  treev_PrintLineTo( self, ShadowCenter(parent_shadow),
				   ShadowBottom(parent_shadow) + 1 );
	  else
	  treev_PrintLineTo( self, ShadowRight(parent_shadow),
				   ShadowMiddle(parent_shadow) );
	break;
      case  treev_DogLeg:
	if ( VerticalArrangement )
	  {
          treev_PrintLineTo( self, SC, ST - HalfMWidth );
          treev_PrintLine( self, SC, ST - HalfMWidth, ShadowCenter(parent_shadow),
				 ShadowBottom(parent_shadow) + HalfMWidth );
          treev_PrintLine( self, ShadowCenter(parent_shadow),
				 ShadowBottom(parent_shadow) + HalfMWidth,
				 ShadowCenter(parent_shadow),
				 ShadowBottom(parent_shadow) + 1 );
	  }
	  else
	  {
          treev_PrintLineTo( self, SL - HalfMWidth, SM );
          treev_PrintLine( self, SL - HalfMWidth, SM,
				ShadowRight(parent_shadow) + HalfMWidth,
				ShadowMiddle(parent_shadow) );
          treev_PrintLine( self, ShadowRight(parent_shadow) + HalfMWidth,
				ShadowMiddle(parent_shadow),
				ShadowRight(parent_shadow),
				ShadowMiddle(parent_shadow) );
	  }
        break;
      }
    }
  OUT(Print_Node_Connector);
  }

void treev__Print(struct treev *self, FILE *file, char *processor, char *format, boolean level)
  {
  static struct aptv_print_stream   *print_stream;

  IN(treev_Print);
  if ( ScrollView )
    {
    print_stream = treev_PrintStream( self );
    treev_Print( ScrolledView, file, processor, format, level );
    }
  else
  {
  if ( print_stream )
    treev_SetPrintStream( self, print_stream );
  if ( ! GraphicsInitialized )
      return; /* can't print from ezprint yet */
  treev_PrintObject( self, file, processor, format, level, (void(*)())Printer );
  }
  OUT(treev_Print);
  }

/* ---- printing through a printdev (no window needed) ----
   What prints is what the window shows: the nodes the exposure state has
   open (initially the root and its children; clicking a node opens its
   children and closes its siblings'; Explode opens a whole subtree), laid
   out by the window's own Arrange code, folded by the window's own rule, but
   into the space the page offers instead of the window.  The layout runs in a
   private treev (a clone: its own shadow tree, sizes from printfont metrics,
   all in pixels, 80 to the inch), so a live window is untouched.  A view that
   was never displayed keeps its exposure in such a clone too (the dev_model
   in the instance), changed by the usual ExposeNodeChildren, HideNodeChildren,
   ExplodeNode and ImplodeNode calls; the datastream does not hold it.
   Highlighted and footprinted nodes are selection state and are not printed. */

#define  DevPixelsPerInch   80.0

static long		      DevTx, DevTy, DevTW, DevTH;
static struct treev	     *StashOwner;
static long		      StashAW, StashAH, StashW, StashH;

static struct printfont *Dev_Node_Font(struct treev *self, double *size)
  {
  char			      family[257];
  long			      style, sz, pfstyle = 0;

  fontdesc_ExplodeFontName( NodeFontName ? NodeFontName : "andysans10b",
			    family, sizeof(family), &style, &sz );
  if ( style & fontdesc_Bold )    pfstyle |= printfont_BOLD;
  if ( style & fontdesc_Italic )  pfstyle |= printfont_ITALIC;
  *size = (sz > 0) ? (double) sz : 12.0;
  return  printfont_Lookup( family, pfstyle );
  }

static void Dev_Names(struct treev *self, struct tree_node *node, struct printfont *f, double size, long *maxw)
  {
  char			     *name;
  long			      w;

  for ( ; node; node = RightNode(node) )
    {
    name = NodeCaptionName(node);
    if ( f  &&  name )
      {
      w = (long) (printfont_StringWidth( f, name, strlen( name ), size ) + 0.999);
      if ( w > *maxw )  *maxw = w;
      }
    Dev_Names( self, ChildNode(node), f, size, maxw );
    }
  }

/* cell sizes from font metrics instead of a drawable (Initialize_Graphics) */
static void Dev_Setup(struct treev *self)
  {
  struct printfont	     *f;
  double		      size;
  long			      maxw = 0, mw = 0;

  f = Dev_Node_Font( self, &size );
  if ( RootNode )  Dev_Names( self, RootNode, f, size, &maxw );
  MaxNameWidth = maxw;
  MaxNameHeight = f ? (long) (printfont_Ascent( f, size ) + printfont_Descent( f, size ) + 0.999) : (long) size;
  if ( f )  mw = (long) (printfont_StringWidth( f, "M", 1, size ) + 0.999);
  mw -= mw % 2;
  MWidth = mw;  HalfMWidth = mw / 2;
  Set_Dimensions( self );
  }

static void Dev_Copy_Style(struct treev *self, struct treev *real)
  {
  struct treev_instance	     *a = self->instance, *b = real->instance;

  a->node_border_style = b->node_border_style;
  a->node_connector_style = b->node_connector_style;
  a->fold = b->fold;
  a->node_filigree = b->node_filigree;
  a->arrangement = b->arrangement;
  a->node_order = b->node_order;
  a->node_width = b->node_width;
  a->node_height = b->node_height;
  a->background_shade = b->background_shade;
  if ( a->node_font_name )  { free( a->node_font_name );  a->node_font_name = NULL; }
  if ( b->node_font_name )  apts_CaptureString( b->node_font_name, &a->node_font_name );
  }

static struct treev *Dev_Clone(struct treev *real)
  {
  struct treev		     *t = treev_New();

  t->instance->data_object = real->instance->data_object;
  Dev_Copy_Style( t, real );
  return  t;
  }

/* the exposure the window starts with: the root, and its children */
static struct treev *Dev_Model(struct treev *real)
  {
  struct treev		     *self = real->instance->dev_model;

  if ( self == NULL )
    {
    self = real->instance->dev_model = Dev_Clone( real );
    if ( RootNode )
      {
      Generate_Shadows( self, RootNode );
      if ( ShadowRootNode )
	{
	ShadowExposed(ShadowNodeDatum(ShadowRootNode)) = true;
	Mark_Child_Exposure( self, ShadowRootNode, true, false );
	}
      }
    }
  return  self;
  }

static void Dev_Copy_Flags(struct treev *dst, struct treev *src)
  {
  struct tree_node	     *a = tree_RootNode( dst->instance->shadow_tree_object ),
			     *b = tree_RootNode( src->instance->shadow_tree_object );
  struct node_shadow	     *da, *db;

  while ( a  &&  b )
    {
    da = ShadowNodeDatum(a);  db = ShadowNodeDatum(b);
    da->exposed = db->exposed;  da->hidden = db->hidden;
    da->children_exposed = db->children_exposed;  da->exploded = db->exploded;
    a = tree_NextNode( dst->instance->shadow_tree_object, a );
    b = tree_NextNode( src->instance->shadow_tree_object, b );
    }
  }

/* the headless versions of the exposure calls */
static void Dev_Expose_Children(struct treev *real, struct tree_node *node)
  {
  struct treev		     *self = Dev_Model( real );
  struct tree_node	     *shadow_node = NodeShadowNode(node), *peer;

  if ( shadow_node == NULL )  return;
  if ( ParentNode(shadow_node) )
    {
    for ( peer = ChildNode(ParentNode(shadow_node)); peer; peer = RightNode(peer) )
      if ( ShadowChildrenExposed(ShadowNodeDatum(peer)) )
	Hide_Node_Children( self, peer );
    }
    else  Hide_Node_Children( self, ShadowRootNode );
  if ( ChildNode(shadow_node) )
    Mark_Child_Exposure( self, shadow_node, true, false );
  }

static void Dev_Hide_Children(struct treev *real, struct tree_node *node)
  {
  struct treev		     *self = Dev_Model( real );
  struct tree_node	     *shadow_node = NodeShadowNode(node);

  if ( shadow_node  &&  ShadowChildrenExposed(ShadowNodeDatum(shadow_node)) )
    Hide_Node_Children( self, shadow_node );
  }

static void Dev_Explode(struct treev *real, struct tree_node *node)
  {
  struct treev		     *self;
  struct tree_node	     *shadow_node;

  Dev_Hide_Children( real, node );
  self = Dev_Model( real );
  if ( (shadow_node = NodeShadowNode(node)) )
    {
    Mark_Child_Exposure( self, shadow_node, true, true );
    ShadowExploded(ShadowNodeDatum(shadow_node)) = true;
    }
  }

/* the box round what has been laid out, as the window's drawing would reach it */
static void Dev_Extent(struct treev *self, struct tree_node *shadow_node, long *e)
  {
  struct node_shadow	     *shadow;
  struct tree_node	     *peer;
  long			      L = 99999, T = 99999, R = 0, B = 0;
  boolean		      folded = false;

  for ( peer = shadow_node; peer; peer = RightNode(peer) )
    {
    shadow = ShadowNodeDatum(peer);
    if ( ShadowExposed(shadow)  &&  !ShadowHidden(shadow) )
      {
      if ( SL < e[0] )  e[0] = SL;
      if ( ST < e[1] )  e[1] = ST;
      if ( SR + 2 > e[2] )  e[2] = SR + 2;
      if ( SB + 2 > e[3] )  e[3] = SB + 2;
      if ( folded = ShadowFolded(shadow) )
	{
	if ( SL - HalfMWidth < L )  L = SL - HalfMWidth;
	if ( ST - HalfMWidth < T )  T = ST - HalfMWidth;
	if ( SR + HalfMWidth > R )  R = SR + HalfMWidth;
	if ( SB + HalfMWidth > B )  B = SB + HalfMWidth;
	}
      if ( ChildNode(peer)  &&  ShadowChildrenExposed(shadow) )
	Dev_Extent( self, ChildNode(peer), e );
      }
    }
  if ( folded )
    {
    if ( L < e[0] )  e[0] = L;
    if ( T < e[1] )  e[1] = T;
    if ( R > e[2] )  e[2] = R;
    if ( B > e[3] )  e[3] = B;
    }
  }

/* Lay out what the exposure state shows into availw x availh pixels with the
   window's Arrange code; leaves the answer in DevTx/Ty (the shift that puts a
   margin round it) and DevTW/TH (its size).  *temp: the returned clone is
   the caller's to destroy (otherwise it is the view's headless model). */
static struct treev *Dev_Layout(struct treev *real, long availw, long availh, boolean *temp)
  {
  struct treev		     *self;
  long			      e[4];
  boolean		      live = real->instance->graphics_initialized  &&
				     real->instance->shadow_tree_object  &&
				     tree_RootNode( real->instance->shadow_tree_object )  &&
				     ShadowExposed(ShadowNodeDatum(tree_RootNode( real->instance->shadow_tree_object )));

  if ( live )
    {
    self = Dev_Clone( real );
    *temp = true;
    if ( RootNode )
      {
      Generate_Shadows( self, RootNode );
      Dev_Copy_Flags( self, real );
      }
    }
    else
    {
    self = Dev_Model( real );
    *temp = false;
    Dev_Copy_Style( self, real );
    }
  DevTx = DevTy = 0;
  DevTW = 80;  DevTH = 40;
  if ( !RootNode  ||  !ShadowRootNode )  return self;
  if ( availw < 1 )  availw = 1;
  if ( availh < 1 )  availh = 1;
  Dev_Setup( self );
  Left = 0;  Top = 0;  Width = availw;  Height = availh;
  GreatestRow = GreatestColumn = 0;
  VerticalOffset = HorizontalOffset = 0;
  Arrange_Tree( self, ShadowRootNode, 0, 0, availw, availh );
  e[0] = e[1] = 99999;  e[2] = e[3] = -99999;
  Dev_Extent( self, ShadowRootNode, e );
  DevTx = HalfMWidth - e[0];
  DevTy = HalfMWidth - e[1];
  DevTW = e[2] - e[0] + MWidth;
  DevTH = e[3] - e[1] + MWidth;
  return  self;
  }

static struct aptv_path *Dev_Path(long count)
  {
  struct aptv_path	     *path = (struct aptv_path *)
	calloc( 1, sizeof(struct aptv_path) + count * sizeof(struct aptv_point) );

  path->count = count;
  return  path;
  }

static void Dev_Point(struct aptv_path *path, long i, long x, long y)
  {
  path->points[i].x = x;
  path->points[i].y = y;
  }

static void Dev_Rect_Path(struct treev *self, long l, long t, long w, long h, boolean filled)
  {
  struct aptv_path	     *path = Dev_Path( 5 );

  Dev_Point( path, 0, l, t );	    Dev_Point( path, 1, l + w, t );
  Dev_Point( path, 2, l + w, t + h );  Dev_Point( path, 3, l, t + h );
  Dev_Point( path, 4, l, t );
  if ( filled )  treev_PrintPathFilled( self, path );
    else  treev_PrintPath( self, path );
  free( path );
  }

static void Dev_Node_Border(struct treev *self, struct node_shadow *shadow)
  {
  boolean		      white = BackgroundShade != 1;	/* a tinted background shows through unless the node is cleared */
  struct aptv_path	     *path;

  treev_SetPrintGrayLevel( self, 1.0 );
  switch ( NodeBorderStyle )
    {
    case  treev_Rectangle:
      if ( white )
	Dev_Rect_Path( self, SL, ST, DropShadow ? SW - 2 : SW - 1, DropShadow ? SH - 2 : SH - 1, true );
      treev_SetPrintGrayLevel( self, 0.0 );
      if ( DropShadow )
	{
	treev_PrintBox( self, SL, ST, SW - 1, SH - 1, 0 );
	treev_PrintLine( self, SR - 1, ST + 2, SR - 1, SB - 1 );
	treev_PrintLine( self, SR - 1, SB - 1, SL + 2, SB - 1 );
	treev_PrintLine( self, SR, ST + 2, SR, SB );
	treev_PrintLine( self, SR, SB, SL + 2, SB );
	}
	else
	treev_PrintBox( self, SL, ST, SW, SH, 0 );
      break;
    case  treev_Circle:
    case  treev_Oval:
      if ( white )
	treev_PrintOval( self, SL, ST, SW - 1, SH - 1, 1 );
      treev_SetPrintGrayLevel( self, 0.0 );
      treev_PrintOval( self, SL, ST, SW - 1, SH - 1, 0 );
      break;
    case  treev_RoundAngle:
      treev_SetPrintGrayLevel( self, 0.0 );
      if ( white )
	treev_PrintFilledRoundBox( self, SL, ST, SW - 1, SH - 1, 10, 1 );
	else
	treev_PrintRoundBox( self, SL, ST, SW - 1, SH - 1, 10 );
      break;
    case  treev_Folder:
      path = Dev_Path( 8 );
      Dev_Point( path, 0, SL + 5, ST );
      Dev_Point( path, 1, SL + SW / 3, ST );
      Dev_Point( path, 2, SL + SW / 3 + 4, ST + 5 );
      Dev_Point( path, 3, SR - 1, ST + 5 );
      Dev_Point( path, 4, SR - 1, SB - 1 );
      Dev_Point( path, 5, SL, SB - 1 );
      Dev_Point( path, 6, SL, ST + 5 );
      Dev_Point( path, 7, SL + 5, ST );
      if ( white )  treev_PrintPathFilled( self, path );
      treev_SetPrintGrayLevel( self, 0.0 );
      treev_PrintPath( self, path );
      free( path );
      break;
    }
  treev_SetPrintGrayLevel( self, 0.0 );
  }

static void Dev_Node_Connector(struct treev *self, struct node_shadow *shadow, struct node_shadow *parent_shadow)
  {
  if ( !ShadowFolded(shadow)  &&  !ShadowFolded(parent_shadow) )
    {
    if ( VerticalArrangement )
      {
      if ( NodeConnectorStyle == treev_DogLeg )
	{
	treev_PrintLine( self, SC, ST, SC, ST - HalfMWidth );
	treev_PrintLine( self, SC, ST - HalfMWidth, ShadowCenter(parent_shadow),
			       ShadowBottom(parent_shadow) + HalfMWidth );
	treev_PrintLine( self, ShadowCenter(parent_shadow), ShadowBottom(parent_shadow) + HalfMWidth,
			       ShadowCenter(parent_shadow), ShadowBottom(parent_shadow) + 1 );
	}
	else
	treev_PrintLine( self, SC, ST, ShadowCenter(parent_shadow), ShadowBottom(parent_shadow) + 1 );
      }
      else
      {
      if ( NodeConnectorStyle == treev_DogLeg )
	{
	treev_PrintLine( self, SL, SM, SL - HalfMWidth, SM );
	treev_PrintLine( self, SL - HalfMWidth, SM, ShadowRight(parent_shadow) + HalfMWidth,
			       ShadowMiddle(parent_shadow) );
	treev_PrintLine( self, ShadowRight(parent_shadow) + HalfMWidth, ShadowMiddle(parent_shadow),
			       ShadowRight(parent_shadow), ShadowMiddle(parent_shadow) );
	}
	else
	treev_PrintLine( self, SL, SM, ShadowRight(parent_shadow), ShadowMiddle(parent_shadow) );
      }
    }
  }

/* Print_Tree, as the window's Draw_Tree draws: exposed nodes, their
   connectors, and the double frame round a folded group */
static void Dev_Print_Tree(struct treev *self, struct tree_node *shadow_node)
  {
  struct node_shadow	     *shadow = NULL, *parent_shadow = NULL;
  struct tree_node	     *shadow_parent, *shadow_peer;
  long			      L = 99999, T = 99999, R = 0, B = 0;
  boolean		      folded = false;
  char			     *caption;

  if ( shadow_node == NULL )  return;
  if ( shadow_parent = ParentNode(shadow_node) )
    parent_shadow = ShadowNodeDatum(shadow_parent);
  for ( shadow_peer = shadow_node; shadow_peer; shadow_peer = RightNode(shadow_peer) )
    {
    shadow = ShadowNodeDatum(shadow_peer);
    folded = ShadowFolded(shadow);
    if ( ShadowExposed(shadow)  &&  !ShadowHidden(shadow) )
      {
      Dev_Node_Border( self, shadow );
      if ( NodeTitle(ShadowedNode(shadow)) )
	treev_PrintString( self, SC, SM + 1, NodeTitle(ShadowedNode(shadow)), 0 );
      caption = NodeCaptionName(ShadowedNode(shadow));
      if ( caption )
	treev_PrintString( self, SC, SM + 1, caption, 0 );
      if ( !folded  &&  parent_shadow )
	Dev_Node_Connector( self, shadow, parent_shadow );
      if ( folded )
	{
	if ( SL < L )  L = SL - HalfMWidth;
	if ( ST < T )  T = ST - HalfMWidth;
	if ( SR > R )  R = SR + HalfMWidth;
	if ( SB > B )  B = SB + HalfMWidth;
	}
      if ( ChildNode(shadow_peer)  &&  ShadowChildrenExposed(shadow) )
	Dev_Print_Tree( self, ChildNode(shadow_peer) );
      }
    }
  if ( folded )
    {
    treev_PrintBox( self, L + 1, T + 1, R - L - 2, B - T - 2, 0 );
    treev_PrintBox( self, L + 2, T + 2, R - L - 4, B - T - 4, 0 );
    }
  }

static void Dev_Printer(struct treev *self)
  {
  treev_SetPrintLineWidth( self, 1 );
  if ( BackgroundShade > 1  &&  BackgroundShade < 100 )
    {
    treev_SetPrintGrayLevel( self, 1.0 - BackgroundShade / 100.0 );
    Dev_Rect_Path( self, 0, 0, DevTW, DevTH, true );
    treev_SetPrintGrayLevel( self, 0.0 );
    }
  treev_SetPrintOrigin( self, DevTx, DevTy );
  treev_SetPrintFont( self, NodeFontName ? NodeFontName : "andysans10b" );
  if ( RootNode  &&  ShadowRootNode )
    Dev_Print_Tree( self, ShadowRootNode );
  }

static void Dev_Avail(long width, long height, long *aw, long *ah)
  {
  *aw = (width > 0) ? (long) (width * DevPixelsPerInch / 72.0) : 520;
  *ah = (height > 0) ? (long) (height * DevPixelsPerInch / 72.0) : 720;
  if ( *ah > 800 )  *ah = 800;	/* a page's height at most */
  }

static void Dev_Fit_Size(long width, long *dw, long *dh)
  {
  double		      w = DevTW * 72.0 / DevPixelsPerInch, h = DevTH * 72.0 / DevPixelsPerInch;

  if ( width > 0  &&  w > (double) width )
    {
    h = h * (double) width / w;
    w = (double) width;
    }
  *dw = (long)( w + 0.5 );
  *dh = (long)( h + 0.5 );
  if ( *dw < 1 )  *dw = 1;
  if ( *dh < 1 )  *dh = 1;
  }

void * treev__GetDevPrintInterface(struct treev *self, char *type)
  {
  if ( type != NULL  &&  strcmp( type, "generic" ) == 0 )
    return (void *) self;
  return NULL;
  }

/* the size of what is open, folded to the width offered, scaled down (never up) if still wider */
void treev__DesiredPrintSize(struct treev *self, long width, long height, enum view_DSpass pass, long *dw, long *dh)
  {
  struct treev		     *t;
  long			      aw, ah;
  boolean		      temp;

  if ( ScrolledView )  self = ScrolledView;
  Dev_Avail( width, height, &aw, &ah );
  t = Dev_Layout( self, aw, ah, &temp );
  Dev_Fit_Size( width, dw, dh );
  StashOwner = self;  StashAW = aw;  StashAH = ah;  StashW = *dw;  StashH = *dh;
  if ( temp )  treev_Destroy( t );
  }

void treev__PrintDevRect(struct treev *self, struct printdev *d, long logw, long logh, struct rectangle *visrect)
  {
  struct treev		     *t;
  long			      aw, ah;
  boolean		      temp;

  if ( ScrolledView )  self = ScrolledView;
  if ( StashOwner == self  &&  StashW == logw  &&  StashH == logh )
    { aw = StashAW;  ah = StashAH; }
    else  Dev_Avail( logw, logh, &aw, &ah );
  t = Dev_Layout( self, aw, ah, &temp );
  treev_PrintDevFit( t, d, logw, logh, DevTW, DevTH, (void (*)()) Dev_Printer );
  if ( temp )  treev_Destroy( t );
  }

/* A document that is only a tree: one page, laid out into the margin box, at
   its top left, scaled down when still too big. */
void treev__PrintDevDoc(struct treev *self, struct printdev *d, long pagew, long pageh)
  {
  long			      marginw = (pagew >= 288) ? 72 : 0;
  long			      marginh = (pageh >= 288) ? 72 : 0;
  long			      areaw = pagew - 2 * marginw, areah = pageh - 2 * marginh;
  struct treev		     *t;
  long			      aw, ah, w, h;
  boolean		      temp;
  double		      scale = 1.0, sy;

  if ( areaw <= 0  ||  areah <= 0 )  return;
  if ( ScrolledView )  self = ScrolledView;
  aw = (long) (areaw * DevPixelsPerInch / 72.0);
  ah = (long) (areah * DevPixelsPerInch / 72.0);
  t = Dev_Layout( self, aw, ah, &temp );
  Dev_Fit_Size( 1000000L, &w, &h );
  if ( temp )  treev_Destroy( t );
  StashOwner = self;  StashAW = aw;  StashAH = ah;  StashW = w;  StashH = h;
  if ( w > areaw )  scale = (double) areaw / (double) w;
  sy = (double) areah / (double) h;
  if ( sy < scale )  scale = sy;
  if ( !print_NewPage( print_UsualPageNumbering ) )  return;
  printdev_Save( d );
  printdev_ClipRect( d, (double) marginw, (double) marginh, (double) areaw, (double) areah );
  printdev_Translate( d, (double) marginw, (double) marginh + (double) areah - scale * (double) h );
  if ( scale < 1.0 )
    printdev_Scale( d, scale, scale );
  treev_PrintDevRect( self, d, w, h, NULL );
  printdev_Restore( d );
  }

struct view * treev__GetApplicationLayer(struct treev *self)
  {
  register struct scroll     *view;
  register long		      mode = NULL;

  IN(treev_GetApplicationLayer);
  if ( Scroll & treev_Left )	mode |= scroll_LEFT;
  if ( Scroll & treev_Bottom )	mode |= scroll_BOTTOM;
  view = scroll_Create( self, mode );
  scroll_SetView( view, self );
  OUT(treev_GetApplicationLayer);
  return  (struct view *) view;
  }


static void			      y_getinfo(struct treev *self, struct range *total, struct range *seen, struct range *dot), y_setframe(struct treev *self, int place, long pos, long outof),
				      x_getinfo(struct treev *self, struct range *total, struct range *seen, struct range *dot), x_setframe(struct treev *self, long place, long pos, long outof),
				      y_endzone(struct treev *self, int zone, int action),  x_endzone(struct treev *self, long zone, long action);
static long			      y_whatisat(struct treev *self, long pos, long outof), x_whatisat(struct treev *self, long pos, long outof);
static struct scrollfns		      vertical_scroll_interface =
		{ y_getinfo, y_setframe, y_endzone, y_whatisat };
static struct scrollfns		      horizontal_scroll_interface =
		{ x_getinfo, x_setframe, x_endzone, x_whatisat };

struct scrollfns * treev__GetInterface(struct treev *self, char *interface_name)
  {
  register struct scrollfns  *interface = NULL;

  IN(treev_GetInterface);
  DEBUGst(Interface Name,interface_name);
  if ( (Scroll & treev_Left)  &&
	apts_CompareStrings( interface_name, "scroll,vertical" ) == 0 )
    interface = &vertical_scroll_interface;
    else
    if ( (Scroll & treev_Bottom)  &&
	  apts_CompareStrings( interface_name, "scroll,horizontal" ) == 0 )
      interface = &horizontal_scroll_interface;
  OUT(treev_GetInterface);
  return  interface;
  }

static void y_getinfo(struct treev *self, struct range *total, struct range *seen, struct range *dot)
  {
  register long		      extent = GreatestRow * RowHeight;
/* debug=1; */
  IN(y_getinfo);
  total->beg = 0;
  total->end = extent;
  DEBUGdt(VerticalOffset,VerticalOffset);
  seen->beg = -VerticalOffset;
  seen->end = min(-VerticalOffset + Height, extent);
  dot->beg = dot->end = 0;
  DEBUGdt(Total-beg, total->beg);  DEBUGdt(Total-end, total->end);
  DEBUGdt(Seen-beg, seen->beg);  DEBUGdt(Seen-end, seen->end);
  OUT(y_getinfo);
/* debug=0; */
  }

static long y_whatisat(struct treev *self, long pos, long outof)
  {
  register long		      value, coord;
/* debug=1; */
  IN(y_whatisat);
  DEBUGlt(Pos,pos);  DEBUGlt(Outof, outof);

    coord = pos * treev_GetLogicalHeight(self);
    coord /= outof;

  value = -VerticalOffset + coord;
  DEBUGlt(Value,value);
  OUT(y_whatisat);
/* debug=0; */
  return  value;
  }

static void y_setframe(struct treev *self, int place, long pos, long outof)
  {
/* debug=1; */
  IN(y_setframe);
  DEBUGdt(Place, place);  DEBUGlt(Pos, pos);  DEBUGlt(Outof, outof);
  PendingVerticalOffset = -(place - pos);
  if ( -PendingVerticalOffset >= GreatestRow * RowHeight )
    PendingVerticalOffset = -((GreatestRow-1) * RowHeight);
  DEBUGdt(PendingVerticalOffset,PendingVerticalOffset);
  PendingUpdate = Redisplay;
  treev_WantUpdate( self, self );
  OUT(y_setframe);
/* debug=0; */
  }

static void y_endzone(struct treev *self, int zone, int action)
  {
  register long		      nrows, proposed_offset;
/* debug=1; */
  IN(y_endzone);
  DEBUGdt(Zone,zone);  DEBUGdt(Action,action);
  if ( zone == scroll_TOPENDZONE )
    { DEBUG(Top);
    proposed_offset = 0;
    }
    else
    { DEBUG(Bottom);
    nrows = Height / RowHeight;
    proposed_offset = (nrows - 2)*RowHeight - (GreatestRow * RowHeight);
    }
  DEBUGdt(proposed_offset,proposed_offset);
  if (proposed_offset != PendingVerticalOffset) 
    {
    PendingVerticalOffset = proposed_offset; 
    PendingUpdate = Redisplay;
    treev_WantUpdate( self, self );
    }
  OUT(y_endzone);
/* debug=0; */
  }

/* HorizontalOffset will be positive to center image */

static void x_getinfo(struct treev *self, struct range *total, struct range *seen, struct range *dot)
  {
  register long		      extent = GreatestColumn * ColumnWidth;
/*debug=1;*/
  IN(x_getinfo);
  total->beg = 0;
  total->end = extent;
  DEBUGdt(HorizontalOffset,HorizontalOffset);
  seen->beg = max(0, -HorizontalOffset);
  seen->end = min(seen->beg + Width, extent);
  dot->beg = dot->end = 0;
  DEBUGdt(Total-beg, total->beg);  DEBUGdt(Total-end, total->end);
  DEBUGdt(Seen-beg, seen->beg);  DEBUGdt(Seen-end, seen->end);
  OUT(x_getinfo);
/*debug=0;*/
  }

static long x_whatisat(struct treev *self, long pos, long outof)
  {
  register long		      value, coord, extent = GreatestColumn * ColumnWidth;
/*debug=1;*/
  IN(x_whatisat);
  DEBUGlt(Pos,pos);  DEBUGlt(Outof, outof);

    coord = pos * treev_GetLogicalWidth(self);
    coord /= outof;

  value = -HorizontalOffset + coord;
  DEBUGlt(Value,value);
  OUT(x_whatisat);
/*debug=0;*/
  return value;
  }

static void x_setframe(struct treev *self, long place, long pos, long outof)
  {
  register long		      delta, ncols, extent = GreatestColumn * ColumnWidth;
/*debug=1;*/
  IN(x_setframe);
  DEBUGdt(Place,place);  DEBUGlt(Pos,pos);  DEBUGlt(Outof,outof );
  PendingHorizontalOffset = -(place - pos);
  DEBUGdt(PendingHorizontalOffset,PendingHorizontalOffset);
  if ( -PendingHorizontalOffset >= extent )
    PendingHorizontalOffset = -((GreatestColumn-1) * ColumnWidth);
  DEBUGdt(PendingHorizontalOffset,PendingHorizontalOffset);
  PendingUpdate = Redisplay;
  treev_WantUpdate( self, self );
  OUT(x_setframe);
/*debug=0;*/
  }

static void x_endzone(struct treev *self, long zone, long action)
  {
  register long		      proposed_offset, ncols;
/*debug=1;*/
  IN(x_endzone);
  DEBUGdt(Zone,zone);  DEBUGdt(Action,action);
  if ( zone == scroll_TOPENDZONE )
    { DEBUG(Left);
    proposed_offset = 0;
    }
    else
    { DEBUG(Right);
    ncols = Width / ColumnWidth;
    proposed_offset = (ncols-2)*ColumnWidth - (GreatestColumn * ColumnWidth);
    }
  DEBUGdt(proposed_offset,proposed_offset);
  if (proposed_offset != PendingHorizontalOffset) 
    {
    PendingHorizontalOffset = proposed_offset; 
    PendingUpdate = Redisplay;
    treev_WantUpdate( self, self );
    }
  OUT(x_endzone);
/*debug=0;*/
  }

static int Arrange_Tree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height)
  {
  IN(Arrange_Tree);
  if ( VerticalArrangement )
    Arrange_Vertical_Tree( self, shadow_node, left, top, width, height );
    else
    Arrange_Horizontal_Tree( self, shadow_node, left, top, width, height );
  OUT(Arrange_Tree);
  }

static int Arrange_Horizontal_Tree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height)
  {
  register boolean	      folded = false;
  register long		      L = left, T = top, top_offset,
			      peers = 0, column = 0, columns = 1,
			      row = 0, rows, indent;
  register struct node_shadow *shadow;
  register struct tree_node   *shadow_parent, *shadow_peer;

  IN(Arrange_Horizontal_Tree);
  peers = 1 + tree_PeerNodeCount( ShadowTree, shadow_node );
  rows = (height / RowHeight) ? (height / RowHeight) : 1;
  if ( Fold )
    columns = peers / rows + ((peers % rows) ? 1 : 0);
  DEBUGdt(Peers,peers);  DEBUGdt(Columns,columns);  DEBUGdt(Rows,rows);
  GreatestColumn += columns;
  DEBUGdt(GreatestColumn,GreatestColumn);
  if ( peers > rows  &&  Fold )
    { DEBUG(Fold);
    folded = true;
    if ( NodeOrderColumnMajor )
      {
      if ( (indent = ((peers / columns) + ((peers % columns) ? 1 : 0))) <= rows )
        T += (height - (indent * RowHeight)) / 2;
      }
      else
      T += (top_offset = (height - (rows * RowHeight)) / 2);
    }
    else
    T += (height - (peers * RowHeight)) / 2;
  if ( ! folded )    rows = peers;
  GreatestRow = max( GreatestRow, rows );
  shadow_peer = shadow_node;
  while ( shadow_peer )
    {
    shadow = ShadowNodeDatum(shadow_peer);
    DEBUGst(Node Name,NodeName(ShadowedNode(shadow)));
    if ( ShadowExposed(shadow)  &&  !ShadowHidden(shadow) )
      { DEBUG(Exposed);
      ShadowFolded(shadow) = folded;
      if ( ShadowExploded(shadow) )
	Arrange_Horizontal_Exploded_Tree( self, shadow_peer,
	    left + (columns * ColumnWidth), top, width, height );
        else  if ( ChildNode(shadow_peer)  &&  ShadowChildrenExposed(shadow) )
	Arrange_Horizontal_Tree( self, ChildNode(shadow_peer),
	    left + (columns * ColumnWidth), top, width, height );
      if ( NodeOrderRowMajor )
	{
        if ( row++ )
	  if ( row > rows  &&  folded )
            {
            row = 1;
            T = top + top_offset;
	    L += ColumnWidth;
            }
            else  T += RowHeight;
	}
	else
	{
	if ( ! folded  &&  row++ )
	  T += RowHeight;
	  else
	  if ( column++ )
	    if ( column > columns )
	      {
	      column = 1;
	      T += RowHeight;
	      L  = left;
	      }
	      else  L += ColumnWidth;
	}
      SL = L + HalfMWidth + HorizontalOffset;
      ST = T + HalfMWidth + VerticalOffset;
      SW = CellWidth;  SH = CellHeight;
      }
    shadow_peer = RightNode(shadow_peer);
    }
  DEBUG(Peers Done);
  if ( (shadow_parent = ParentNode(shadow_node))  &&
       (shadow = ShadowNodeDatum(shadow_parent)) )
    {
    ShadowChildrenFolded(shadow) = folded;
    ShadowChildrenColumnCount(shadow) = columns;
    DEBUGdt(ColumnCount,ShadowChildrenColumnCount(shadow));
    }
  OUT(Arrange_Horizontal_Tree);
  }

static int Arrange_Vertical_Tree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height)
  {
  register boolean	      folded = false;
  register long		      L = left, T = top, left_offset,
			      peers = 0, column = 0, columns,
			      row = 0, rows = 1, indent;
  register struct node_shadow *shadow;
  register struct tree_node   *shadow_parent, *shadow_peer;

  IN(Arrange_Vertical_Tree);
  peers = 1 + tree_PeerNodeCount( ShadowTree, shadow_node );
  columns = (width / ColumnWidth) ? (width / ColumnWidth) : 1;
  if ( Fold )
    rows = peers / columns + ((peers % columns) ? 1 : 0);
  DEBUGdt(Peers,peers);  DEBUGdt(Columns,columns);  DEBUGdt(Rows,rows);
  GreatestRow += rows;
  DEBUGdt(GreatestRow,GreatestRow);
  if ( peers > columns  &&  Fold )
    { DEBUG(Fold);
    folded = true;
    if ( NodeOrderColumnMajor )
      {
      if ( (indent = ((peers / rows) + ((peers % rows) ? 1 : 0))) <= columns )
        L += (width - (indent * ColumnWidth)) / 2;
      }
      else
      L += (left_offset = (width - (columns * ColumnWidth)) / 2);
    }
    else
    L += (width - (peers * ColumnWidth)) / 2;
  if ( ! folded )    columns = peers;
  GreatestColumn = max( GreatestColumn, columns );
  shadow_peer = shadow_node;
  while ( shadow_peer )
    {
    shadow = ShadowNodeDatum(shadow_peer);
    DEBUGst(Node Name,NodeName(ShadowedNode(shadow)));
    if ( ShadowExposed(shadow)  &&  !ShadowHidden(shadow) )
      { DEBUG(Exposed);
      ShadowFolded(shadow) = folded;
      if ( ShadowExploded(shadow) )
	Arrange_Vertical_Exploded_Tree( self, shadow_peer,
	    left, top + (rows * RowHeight), width, height );
        else  if ( ChildNode(shadow_peer)  &&  ShadowChildrenExposed(shadow) )
        Arrange_Vertical_Tree( self, ChildNode(shadow_peer),
	    left, top + (rows * RowHeight), width, height );
      if ( NodeOrderRowMajor )
	{
        if ( column++ )
	  if ( column > columns  &&  folded )
            {
            column = 1;
            L = left + left_offset;
	    T += RowHeight;
            }
            else  L += ColumnWidth;
	}
	else
	{
	if ( ! folded  &&  column++ )
	  L += ColumnWidth;
	  else
	  if ( row++ )
	    if ( row > rows )
	      {
	      row = 1;
	      T = top;
	      L += ColumnWidth;
	      }
	      else  T += RowHeight;
	}
      SL = L + HalfMWidth + HorizontalOffset;
      ST = T + HalfMWidth + VerticalOffset;
      SW = CellWidth;  SH = CellHeight;
      }
    shadow_peer = RightNode(shadow_peer);
    }
  DEBUG(Peers Done);
  if ( (shadow_parent = ParentNode(shadow_node))  &&
       (shadow = ShadowNodeDatum(shadow_parent)) )
    {
    ShadowChildrenFolded(shadow) = folded;
    ShadowChildrenRowCount(shadow) = rows;
    DEBUGdt(RowCount,ShadowChildrenRowCount(shadow));
    }
  OUT(Arrange_Vertical_Tree);
  }

static int Arrange_Exploded_Tree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height)
  {
  if ( VerticalArrangement )
    Arrange_Vertical_Exploded_Tree( self, shadow_node, left, top, width, height );
    else
    Arrange_Horizontal_Exploded_Tree( self, shadow_node, left, top, width, height );
  }

static long Compute_Horizontal_Exploded_SubTree_Heights(struct treev *self, struct tree_node *shadow_node)
  {
  register struct tree_node  *shadow_peer;
  register struct node_shadow *shadow;
  register long		      height = 0;

  IN(Compute_Horizontal_Exploded_SubTree_Heights);
  if ( shadow_peer = ChildNode(shadow_node) )
    while ( shadow_peer )
      {
      height += Compute_Horizontal_Exploded_SubTree_Heights( self, shadow_peer );
      shadow_peer = RightNode(shadow_peer);
      }
    else height = CellHeight + HalfMWidth;
  DEBUGdt(height,height);
  shadow = ShadowNodeDatum(shadow_node);
  ShadowSubHeight(shadow) = height;
  OUT(Compute_Horizontal_Exploded_SubTree_Heights);
  return  height;
  }

static int Arrange_Horizontal_Exploded_Tree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height)
  {
  register long		      sub_height;

  IN(Arrange_Horizontal_Exploded_Tree);
  ShadowExploded(ShadowNodeDatum(shadow_node)) = true;
  sub_height = Compute_Horizontal_Exploded_SubTree_Heights( self, shadow_node );
  DEBUGdt(sub_height,sub_height);
  GreatestRow = sub_height/RowHeight;
  Arrange_Horizontal_Exploded_SubTree( self, shadow_node, left,
			Middle - ShadowSubHeight(ShadowNodeDatum(shadow_node))/2,
			width, ShadowSubHeight(ShadowNodeDatum(shadow_node)) );
  OUT(Arrange_Horizontal_Exploded_Tree);
  }

static int Arrange_Horizontal_Exploded_SubTree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height)
  {
  register struct node_shadow *shadow;
  register struct tree_node  *shadow_peer;
  register long		      T = top, H;

  IN(Arrange_Horizontal_Exploded_SubTree);
  if ( shadow_peer = ChildNode(shadow_node) )
    {
    ShadowChildrenColumnCount(ShadowNodeDatum(shadow_node)) = 1;
    GreatestColumn++;
    while ( shadow_peer )
      {
      shadow = ShadowNodeDatum(shadow_peer);
      ShadowExploded(shadow) = true;
      H = ShadowSubHeight(shadow);
      SL = left + HalfMWidth + HorizontalOffset;
      ST = ((T + H/2) - CellHeight/2) + HalfMWidth + VerticalOffset;
      SW = CellWidth;  SH = CellHeight;
      Arrange_Horizontal_Exploded_SubTree( self, shadow_peer, left + ColumnWidth,
					     T, width, H );
      T += H;
      shadow_peer = RightNode(shadow_peer);
      }
    }
  OUT(Arrange_Horizontal_Exploded_SubTree);
  }

static long Compute_Vertical_Exploded_SubTree_Widths(struct treev *self, struct tree_node *shadow_node)
  {
  register struct tree_node  *shadow_peer;
  register struct node_shadow *shadow;
  register long		      width = 0;

  IN(Compute_Vertical_Exploded_SubTree_Widths);
  if ( shadow_peer = ChildNode(shadow_node) )
    while ( shadow_peer )
      {
      width += Compute_Vertical_Exploded_SubTree_Widths( self, shadow_peer );
      shadow_peer = RightNode(shadow_peer);
      }
    else width = CellWidth + HalfMWidth;
  DEBUGdt(width,width);
  shadow = ShadowNodeDatum(shadow_node);
  ShadowSubWidth(shadow) = width;
  OUT(Compute_Vertical_Exploded_SubTree_Widths);
  return  width;
  }

static int Arrange_Vertical_Exploded_Tree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height)
  {
  register long		      sub_width;

  IN(Arrange_Vertical_Exploded_Tree);
  ShadowExploded(ShadowNodeDatum(shadow_node)) = true;
  sub_width = Compute_Vertical_Exploded_SubTree_Widths( self, shadow_node );
  DEBUGdt(Sub-width,sub_width);
  GreatestColumn = sub_width/ColumnWidth;
  Arrange_Vertical_Exploded_SubTree( self, shadow_node,
			Center - ShadowSubWidth(ShadowNodeDatum(shadow_node))/2,
			top, ShadowSubWidth(ShadowNodeDatum(shadow_node)), height );
  OUT(Arrange_Vertical_Exploded_Tree);
  }

static int Arrange_Vertical_Exploded_SubTree(struct treev *self, struct tree_node *shadow_node, long left, long top, long width, long height)
  {
  register struct node_shadow *shadow;
  register struct tree_node  *shadow_peer;
  register long		      L = left, W;

  IN(Arrange_Vertical_Exploded_SubTree);
  if ( shadow_peer = ChildNode(shadow_node) )
    {
    ShadowChildrenRowCount(ShadowNodeDatum(shadow_node)) = 1;
    GreatestRow++;
    while ( shadow_peer )
      {
      shadow = ShadowNodeDatum(shadow_peer);
      ShadowExploded(shadow) = true;
      W = ShadowSubWidth(shadow);
      SL = ((L + W/2) - CellWidth/2) + HalfMWidth + HorizontalOffset;
      ST = top + HalfMWidth + VerticalOffset;
      SW = CellWidth;  SH = CellHeight;
      Arrange_Vertical_Exploded_SubTree( self, shadow_peer, L, top + RowHeight, W, height );
      L += W;
      shadow_peer = RightNode(shadow_peer);
      }
    }
  OUT(Arrange_Vertical_Exploded_SubTree);
  }

static int Mark_Child_Exposure(struct treev *self, struct tree_node *shadow_node, boolean state, boolean recursive)
  {
  register struct tree_node  *shadow_peer = ChildNode(shadow_node);
  register struct node_shadow *shadow = ShadowNodeDatum(shadow_node);

  IN(Mark_Child_Exposure);
  ShadowChildrenExposed(shadow) = state;
  if ( state == false )
    {
    ShadowChildrenRowCount(shadow) = 0;
    ShadowExploded(shadow) = false;
    }
  while ( shadow_peer )
    {
    shadow = ShadowNodeDatum(shadow_peer);
    ShadowExposed(shadow) = state;
    if ( state == false )
      ShadowExploded(ShadowNodeDatum(shadow_node)) = false;
    if ( recursive  ||  state == false )
      Mark_Child_Exposure( self, shadow_peer, state, recursive );
    shadow_peer = RightNode(shadow_peer);
    }
  OUT(Mark_Child_Exposure);
  }

static int Draw_Tree(struct treev *self, struct tree_node *shadow_node)
  {
  register struct node_shadow *shadow, *parent_shadow = NULL;
  register struct tree_node   *shadow_parent, *shadow_peer;
  register long		       L, T, R, B;
  register boolean	       folded = false;

  IN(Draw_Tree);
  if( ViewLinked )
  {
  DEBUGst(Given Node Name,NodeName(ShadowedNode(ShadowNodeDatum(shadow_node))));
  L = T = 99999; R = B = 0;
  if ( treev_GetFont( self ) != NodeFont )
    treev_SetFont( self, NodeFont );
  shadow_peer = shadow_node;
  if ( shadow_parent = ParentNode(shadow_node) )
    parent_shadow = ShadowNodeDatum(shadow_parent);
  while ( shadow_peer )
    {
    shadow = ShadowNodeDatum(shadow_peer);
    folded = ShadowFolded(shadow);
    DEBUGst(Node Name,NodeName(ShadowedNode(shadow)));
    ShadowVisible(shadow) = false;
    if ( ShadowExposed(shadow) )
      { DEBUG(Exposed);
      if ( SB > (Top - RowHeight)    &&  ST < (Bottom + RowHeight)  &&
	   SR > (Left - ColumnWidth) &&  SL < (Right + ColumnWidth) )
	{
	ShadowVisible(shadow) = true;
        Draw_Node_Border( self, shadow );
	Clear_Shadow( self, shadow );
	Draw_Node_Title( self, shadow );
	Draw_Node_Caption( self, shadow, NoHalo );
	if ( ShadowHighlighted(shadow) )
	  Highlight_Node_Shadow( self, shadow );
	else
	  if ( ShadowFootprinted(shadow) )
            Footprint_Node_Shadow( self, shadow );
	}
      if ( ! folded  &&  parent_shadow )
	Draw_Node_Connector( self, shadow, parent_shadow );
      if ( ChildNode(shadow_peer)  &&  ShadowChildrenExposed(shadow) )
	{ DEBUG(Expose Children);
        Draw_Tree( self, ChildNode(shadow_peer) );
	}
      }
    if ( folded )
      {
      if ( SL < L )  L = SL - HalfMWidth;
      if ( ST < T )  T = ST - HalfMWidth;
      if ( SR > R )  R = SR + HalfMWidth;
      if ( SB > B )  B = SB + HalfMWidth;
      }
    shadow_peer = RightNode(shadow_peer);
    }
  if ( folded )
    {
    treev_DrawRectSize( self, L+1, T+1, R-L-2, B-T-2 );
    treev_DrawRectSize( self, L+2, T+2, R-L-4, B-T-4 );
    if ( parent_shadow  &&  !ShadowFolded(shadow) )
      {
      treev_MoveTo( self, SC, T );
      treev_DrawLineTo( self, SC, SB+1 );
      }
    }
  }
  OUT(Draw_Tree);
  }

static int Draw_Background(struct treev *self)
  {
  register long		      left, top, width, height;

  IN(Draw_Background);
  if ( ViewLinked && BackgroundShade )
    {
    DEBUGxt(CN,CurrentNode);  DEBUGxt(CNS,CurrentNodeShadow);
    if ( VerticalArrangement )
      {
      left = Left;
      top = Top + VerticalOffset + (GreatestRow * RowHeight) +
	     (DropShadow * 2);
      if ( ! ShadowFolded(CurrentNodeShadow) )
        top -= HalfMWidth;
      top--;
      }
      else
      {
      left = Left + HorizontalOffset + (GreatestColumn * ColumnWidth) +
	    (DropShadow * 2);
      if ( ! ShadowFolded(CurrentNodeShadow) )
	left -= HalfMWidth;
      top = Top;
      }
    width = Right - left + 1;
    height = Bottom - top + 1;
    if ( BackgroundNonWhite )
      treev_SetTransferMode( self, graphic_COPY );
    else {
	treev_FlipColors(self);
    }
    DEBUGdt(l,left);DEBUGdt(t,top);DEBUGdt(w,width);DEBUGdt(h,height);
    treev_FillRectSize( self, left, top, width, height, BackgroundPattern );
    if(!BackgroundNonWhite) treev_RestoreColors(self);
    treev_SetTransferMode( self, graphic_COPY );
    }
  OUT(Draw_Background);
  }

static int Fill_Background(struct treev *self)
  {
  if ( BackgroundShade )
    {
    if ( BackgroundNonWhite )
      {
      BackgroundPattern = treev_GrayPattern( self, BackgroundShade, 100 );
      treev_SetTransferMode( self, graphic_COPY );
      treev_FillRect( self, Bounds, BackgroundPattern );
      }
      else
      {
      treev_FlipColors(self);
      treev_FillRect( self, Bounds, BackgroundPattern );
      treev_RestoreColors(self);
      }
    treev_SetTransferMode( self, graphic_COPY );
    }
  }

static int Draw_Node_Caption(struct treev *self, struct node_shadow *shadow, boolean halo)
  {
  register short	       i, j;

  IN(Draw_Node_Caption);
  if ( NodeCaptionName(ShadowedNode(shadow)) )
    { DEBUG(Captioned);
    if ( halo )
    {
	treev_FlipColors(self);
      for ( i = -1; i < 2; i++ )
      for ( j = -1; j < 2; j++ )
	{
        treev_MoveTo( self, SC + i, SM+1 + j );
        treev_DrawString( self, NodeCaptionName(ShadowedNode(shadow)), Balanced );
      }
      treev_RestoreColors(self);
    }
    treev_MoveTo( self, SC, SM+1 );
    treev_DrawString( self, NodeCaptionName(ShadowedNode(shadow)), Balanced );
    }
  OUT(Draw_Node_Caption);
  }

static int Draw_Node_Title(struct treev *self, struct node_shadow *shadow)
  {
  IN(Draw_Node_Title);
  if ( NodeTitle(ShadowedNode(shadow)) )
    { DEBUG(Titled);
/*===*/  treev_MoveTo( self, SC, SM+1 );
    treev_DrawString( self, NodeTitle(ShadowedNode(shadow)), Balanced );
    }
  OUT(Draw_Node_Title);
  }

static int Draw_Node_Border(struct treev *self, struct node_shadow *shadow)
  {
  IN(Draw_Node_Border);
  switch ( NodeBorderStyle )
    {
    case  treev_Rectangle:
      if ( DropShadow )
        { DEBUG(DropShadow);
        treev_DrawRectSize( self, SL, ST, SW-2, SH-2 );
/*===suppress until Leaf attribute intriduced
	if ( ChildNode(ShadowedNode(shadow)) )
===*/
	  {
          treev_MoveTo( self, SR-1, ST+2 );
          treev_DrawLineTo( self, SR-1, SB-1 );
          treev_DrawLineTo( self, SL+2, SB-1 );
          treev_MoveTo( self, SR, ST+2 );
          treev_DrawLineTo( self, SR, SB );
          treev_DrawLineTo( self, SL+2, SB );
	  }
        }
        else
        treev_DrawRect( self, ShadowBounds(shadow) );
      break;
    case  treev_Oval:
    case  treev_Circle:
      treev_DrawOval( self, ShadowBounds(shadow) );
      break;
    case  treev_RoundAngle:
      treev_DrawRRectSize( self, SL, ST, SW-2, SH-2, 10, 10 );
      break;
    case  treev_Folder:
      treev_MoveTo( self, SL + 5, ST );
      treev_DrawLineTo( self, SL + SW/3, ST );
      treev_DrawLineTo( self, SL + SW/3+4, ST+5 );
      treev_DrawLineTo( self, SR-1, ST+5 );
      treev_DrawLineTo( self, SR-1, SB-1 );
      treev_DrawLineTo( self, SL, SB-1 );
      treev_DrawLineTo( self, SL, ST+5 );
      treev_DrawLineTo( self,SL+5, ST );
      break;
    }
  OUT(Draw_Node_Border);
  }

static int Draw_Node_Connector(struct treev *self, struct node_shadow *shadow, struct node_shadow *parent_shadow)
  {
  IN(Draw_Node_Connector);
  if ( !ShadowFolded(shadow)  &&  !ShadowFolded(parent_shadow) )
    { DEBUG(Connect to Parent);
    if ( VerticalArrangement )
      treev_MoveTo( self, SC, ST );
      else
      treev_MoveTo( self, SL, SM );
    switch ( NodeConnectorStyle )
      {
      case  treev_Direct:
	if ( VerticalArrangement )
	  treev_DrawLineTo( self, ShadowCenter(parent_shadow),
				  ShadowBottom(parent_shadow) + 1 );
	  else
	  treev_DrawLineTo( self, ShadowRight(parent_shadow),
				  ShadowMiddle(parent_shadow) );
	break;
      case  treev_DogLeg:
	if ( VerticalArrangement )
	  {
          treev_DrawLineTo( self, SC, ST - HalfMWidth );
          treev_DrawLineTo( self, ShadowCenter(parent_shadow),
				  ShadowBottom(parent_shadow) + HalfMWidth );
          treev_DrawLineTo( self, ShadowCenter(parent_shadow),
				  ShadowBottom(parent_shadow) + 1 );
	  }
	  else
	  {
          treev_DrawLineTo( self, SL - HalfMWidth, SM );
          treev_DrawLineTo( self, ShadowRight(parent_shadow) + HalfMWidth,
				  ShadowMiddle(parent_shadow) );
          treev_DrawLineTo( self, ShadowRight(parent_shadow),
				  ShadowMiddle(parent_shadow) );
	  }
        break;
      }
    }
  OUT(Draw_Node_Connector);
  }

static struct node_shadow * Node_Shadow(struct treev *self, struct tree_node *node)
  {
  register struct tree_node  *candidate;
  register struct node_shadow *shadow = NULL, *shadow_candidate;

  IN(Node_Shadow);
  if ( node )
    { DEBUGst(Node Name,tree_NodeName( Tree, node ) );
    candidate = ShadowRootNode;
    while ( candidate )
      {
      shadow_candidate = ShadowNodeDatum(candidate);
      DEBUGst(Candidate Name,tree_NodeName( Tree, ShadowedNode(shadow_candidate) ) );
      if ( ShadowedNode(shadow_candidate) == node )
	{
	shadow = shadow_candidate;
	break;
	}
      candidate = NextShadowNode(candidate);
      }
    }
  OUT(Node_Shadow);
  return  shadow;
  }

tree_type_node Node_Shadow_Node(struct treev *self, struct tree_node *node)
  {
  register struct tree_node  *candidate, *shadow_node = NULL;
  register struct node_shadow *shadow = NULL;

  IN(Node_Shadow_Node);
  if ( node )
    { DEBUGst(Node Name,tree_NodeName( Tree, node ) );
    candidate = ShadowRootNode;
    while ( candidate )
      {
      shadow = ShadowNodeDatum(candidate);
      DEBUGst(Candidate Name,NodeName(ShadowedNode(shadow)));
      if ( ShadowedNode(shadow) == node )
	{
	shadow_node = candidate;
	break;
	}
      candidate = NextShadowNode(candidate);
      }
    }
  OUT(Node_Shadow_Node);
  return  shadow_node;
  }

static struct node_shadow * Create_Shadow(struct treev *self)
  {
  register struct node_shadow *shadow;

  if ( (shadow = (struct node_shadow *)
	    calloc( 1, sizeof(struct node_shadow) )) == NULL )
    { DEBUG(ERROR -- No Space);
/*===*/ printf( "TreeView:  No ShadowTree Node Space.\n" );
    Destroy_Shadows( self, RootNode );
    }
  return  shadow;
  }

static int Generate_Shadows(struct treev *self, struct tree_node *node)
  {
  register long		       status = ok;
  register struct node_shadow *shadow = NULL;
  register struct tree_node   *shadow_node = NULL;

  IN(Generate_Shadows);
  if ( node )
    {
    if ( shadow = Create_Shadow( self ) )
      {
      ShadowedNode(shadow) = node;
      if ( ShadowRootNode )
        {
        if ( LeftNode(node) )
	  shadow_node = tree_CreateRightNode( ShadowTree, NULL,
			shadow, NodeShadowNode(LeftNode(node)) );
	  else
	  if ( RightNode(node) )
	    shadow_node = tree_CreateLeftNode( ShadowTree, NULL,
			    shadow, NodeShadowNode(RightNode(node)) );
	    else
	    if ( ParentNode(node) )
	      shadow_node = tree_CreateChildNode( ShadowTree, NULL,
			    shadow, NodeShadowNode(ParentNode(node)) );
	      else
	      { DEBUG(Orphan Node);
	      status = failure;
	      }
        }
        else  shadow_node = tree_CreateRootNode( ShadowTree, NULL, shadow );
      }
      else
      { DEBUG(ERROR -- No Space);
      status = failure;
      }
    if ( treev_debug  &&  shadow_node )
      tree_SetNodeName( ShadowTree, shadow_node, NodeName(node) );
    if ( shadow_node  &&  ChildNode(node) )
      status = Generate_Children_Shadows( self, node );
    Dump_Trees( self );
    }
  OUT(Generate_Shadows);
  return  status;
  }

static int Generate_Children_Shadows(struct treev *self, struct tree_node *node)
  {
  register long		      status = ok, i, current_level, node_level, start_level;
  register struct node_shadow *shadow = NULL;
  register struct tree_node   *shadow_node = NULL, *shadow_node_parent = NULL;

  IN(Generate_Children_Shadows);
  current_level = start_level = NodeLevel(node);  DEBUGdt(Start Level,start_level);
  shadow_node = NodeShadowNode(node);
  while ( (node = NextNode(node))  &&  (node_level = NodeLevel(node)) > start_level )
    { DEBUGst(Node Name,NodeName(node));  DEBUGdt(Level,node_level);
    if ( shadow = Create_Shadow( self ) )
      {
      ShadowedNode(shadow) = node;
      if ( node_level == current_level )
	{ DEBUG(Same Level);
	shadow_node = tree_CreateRightNode( ShadowTree, NULL, shadow, shadow_node );
	}
	else
	  if ( node_level > current_level )
	    { DEBUG(Deeper Level);
	    shadow_node_parent = shadow_node;
	    shadow_node = tree_CreateChildNode( ShadowTree, NULL,
				shadow, shadow_node_parent );
	    }
	else
	  { DEBUG(Higher Level);
	  for ( i = current_level - node_level; i; i-- )
	    shadow_node_parent = shadow_node = tree_ParentNode( ShadowTree, shadow_node );
	  shadow_node = tree_CreateRightNode( ShadowTree, NULL, shadow, shadow_node );
	  }
      if ( treev_debug )
	tree_SetNodeName( ShadowTree, shadow_node, NodeName(node) );
      current_level = node_level;
      }
      else
      {
      status = failure;
      break;
      }
    }
  OUT(Generate_Children_Shadows);
  return  status;
  }

static int Destroy_Shadows(struct treev *self, struct tree_node *node)
  {
  register struct tree_node  *shadow_node;

  IN(Destroy_Shadows);
  if ( node  &&  (shadow_node = NodeShadowNode(node)) )
    { DEBUGst(Prime Node Name,NodeName(node));
    if ( ChildNode( node ) )
      Destroy_Children_Shadows( self, node );
    if ( ShadowNodeDatum(shadow_node) )
      free( ShadowNodeDatum(shadow_node) );
    tree_DestroyNode( ShadowTree, shadow_node );
    if ( tree_RootNode( ShadowTree ) == NULL )
      MaxNameWidth = MaxPeerCount = MaxLevelCount = 0;
    }
  Dump_Trees( self );
  OUT(Destroy_Shadows);
  }

static int Destroy_Children_Shadows(struct treev *self, struct tree_node *node)
  {
  register struct tree_node  *shadow_node, *next;
  register long		      level;

  IN(Destroy_Children_Shadows);
  if ( node )
    { DEBUGst(Prime Node Name,NodeName(node));
    shadow_node = NodeShadowNode(node);
    level = tree_NodeLevel( ShadowTree, shadow_node );
    next = NodeShadowNode(ChildNode(node));
    while ( next )
    {DEBUGst(Node Name,NodeName(ShadowedNode(ShadowNodeDatum(next))));
      if ( ShadowNodeDatum(next) )
	free( ShadowNodeDatum(next) );
      if ( (next = NextShadowNode(next))  &&
	    tree_NodeLevel( ShadowTree, next ) <= level )
	break;
      }
    tree_DestroyNodeChildren( ShadowTree, shadow_node );
    }
  Dump_Trees( self );
  OUT(Destroy_Children_Shadows);
  }

static int Dump_Trees(struct treev *self)
  {
  register struct tree_node  *node;

  IN(Dump_Trees);
  if ( !treev_debug ) return;
  tree_SetDebug( Tree, 0 );
  printf("\nNodes");
  node = RootNode;
  while ( node )
    {
    printf( "\n%*s%s",(int)(2*tree_NodeLevel(Tree,node)),"",
	    NodeCaptionName(node));
    node = NextNode(node);
    }
  printf("\nShadows");
  node = ShadowRootNode;
  while ( node )
    {
    printf( "\n%*s%s",(int)(2*tree_NodeLevel(ShadowTree,node)),"",
	    NodeCaptionName(ShadowedNode(ShadowNodeDatum(node))));
    node = NextShadowNode(node);
    }
  printf("\n");
  tree_SetDebug( Tree, 1 );
  OUT(Dump_Trees);
  }

void treev__LinkTree(struct treev *self, struct view *parent)
{
    super_LinkTree(self, parent);
    if(ScrollView) {
	scroll_LinkTree(ScrollView, parent);
	scroll_SetView(ScrollView, ScrolledView);
    }
    else {
	super_LinkTree(self, parent);
    }
}

void treev__UnlinkTree(struct treev *self)
{
    super_UnlinkTree(self);
    if(ScrollView) {
	scroll_UnlinkTree(ScrollView);
    }
    else {
	super_UnlinkTree(self);
    }
}
