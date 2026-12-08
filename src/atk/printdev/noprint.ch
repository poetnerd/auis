/* noprint.ch -- a test data object that can NEVER be printed.

   This inset exists so the print tests always have an inset that takes
   the "could not be printed" placeholder path.  It must never gain print
   methods (no GetDevPrintInterface, DesiredPrintSize, PrintDevRect,
   PrintDevDoc, Print); doing so would defeat its purpose.

   Datastream:
	\begindata{noprint,N}
	optional one-line label
	\enddata{noprint,N}
*/

#define noprint_DATACHANGED 1

class noprint : dataobject [dataobj]
{
overrides:
	Read(FILE *file, long id) returns long;
	Write(FILE *file, long id, long level) returns long;
methods:
	SetLabel(char *s);
macromethods:
	GetLabel() (self->label)
classprocedures:
	InitializeObject(struct noprint *self) returns boolean;
	FinalizeObject(struct noprint *self);
data:
	char *label;
};
