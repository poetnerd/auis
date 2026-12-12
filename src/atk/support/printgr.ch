/* printgraphic: a graphic that draws on a printdev, so a view can print
   by running its own screen drawing code.  A view's PrintDevRect makes
   one with SetDevice, installs it as the view's drawable, draws, calls
   Finish and puts its own drawable back.

   Coordinates are the screen's: pixels taken as points, origin at the
   top left of the logical bounds, y down; the device's origin is the
   bottom left of the same rectangle.  Colours, transfer modes, gray
   tiles, fonts and clipping are mapped onto the device; font metrics
   come from the print fonts (see fontdesc.ch), never from a window.
   Pixel operations (BitBlt, WritePixImage, ReadPixImage, WriteImage,
   ReadImage, SetBitAtLoc) and regions draw nothing and are counted. */

struct printdev;

class printgraphic[printgr] : graphic {
overrides:
    DrawLineTo(long XEnd, long YEnd);
    DrawLine(long DeltaX, long DeltaY);
    DrawString(char *Text, short Operation);
    DrawText(char *Text, long TextLength, short Operation);
    DrawRectSize(long x, long y, long width, long height);
    DrawPolygon(struct point *PointArray, short PointCount);
    DrawPath(struct point *PointArray, short PointCount);
    DrawOvalSize(long x, long y, long width, long height);
    DrawArcSize(long x, long y, long width, long height, short StartAngle, short OffsetAngle);
    DrawTrapezoid(long topX, long topY, long topWidth,
		long bottomX, long bottomY, long bottomWidth);
    DrawRgn(struct region *Rgn);
    FillRectSize(long x, long y, long width, long height, struct graphic *Tile);
    FillTrapezoid(long topX, long topY, long topWidth,
		long bottomX, long bottomY, long bottomWidth, struct graphic *Tile);
    FillPolygon(struct point *PointArray, short PointCount, struct graphic *Tile);
    FillOvalSize(long x, long y, long width, long height, struct graphic *Tile);
    FillArcSize(long x, long y, long width, long height,
		short StartAngle, short OffsetAngle, struct graphic *Tile);
    FillRRectSize(long x, long y, long width, long height, long cornerWidth, long cornerHeight, struct graphic *Tile);
    FillRgn(struct region *Rgn, struct graphic *Tile);
    BitBlt(struct rectangle *SrcRect,
		struct graphic *DestGraphic, struct point *DstOrigin,
		struct rectangle *ClipRectList);
    BitBltSize(long srcX, long srcY,
		long dstX, long dstY, long Width, long Height,
		struct graphic *DstGraphic,
		long clipX, long clipY, long clipWidth, long clipHeight);
    SetBitAtLoc(long XPos, long YPos, boolean NewValue);
    WritePixImage(long DestX, long DestY,
		struct pixelimage *SrcPixels, long SrcX, long SrcY,
		long width, long height);
    ReadPixImage(long SrcX, long SrcY,
		struct pixelimage *DestPixels, long DestX, long DestY,
		long width, long height);
    WriteImage(long DestX, long DestY,
		struct image *image, long SrcX, long SrcY,
		long width, long height);
    ReadImage(long SrcX, long SrcY,
		struct image *DestImage, long DestX, long DestY,
		long width, long height);
    SetClippingRegion(struct region *region);
    SetClippingRect(struct rectangle *AdditionalRect);
    ClearClippingRect();
    WhitePattern() returns struct graphic *;
    BlackPattern() returns struct graphic *;
    GrayPattern(short IntensityNum, short IntensityDenom) returns struct graphic *;
    SetForegroundColor(char *colorName, long red, long green, long blue);
    SetBackgroundColor(char *colorName, long red, long green, long blue);
    GetHorizontalResolution() returns long;
    GetVerticalResolution() returns long;
    DisplayClass() returns long;
    ClearColors();
methods:
    /* draw on d into a width x height rectangle */
    SetDevice(struct printdev *d, long width, long height);
    /* undo any clipping left on the device */
    Finish();
    /* how many unsupported operations (pixel ops, regions) were asked for */
    Unsupported() returns long;
classprocedures:
    InitializeClass() returns boolean;
    InitializeObject(struct printgraphic *self) returns boolean;
data:
    struct printdev *dev;
    double tilelevel;		/* a tile: fraction of foreground, 0..1; -1 otherwise */
    boolean clipped;		/* a Save is open on the device for clipping */
    long unsupported;
    boolean devstate;		/* the device holds lastrgb and lastlw */
    double lastrgb[3], lastlw;
};
