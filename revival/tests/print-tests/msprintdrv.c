/* Drives the message server's print queue (MS_PrintMessage and
   PrintPendingRequests, linked from the installed libmssrv.a) without a
   mail store: a message id names a raw message file in msgdir, and the
   queue lives in queuedir instead of the home directory.  ezprint runs as
   the queue code runs it; the driver waits for it after each call.

   Usage:
     msprintdrv queuedir msgdir print id...    print each id (flags 0)
     msprintdrv queuedir msgdir preview id...  preview each id on its own
     msprintdrv queuedir msgdir marked id...   preview as Preview All does:
                                               hold all but the last
     msprintdrv queuedir msgdir preview-all id...  preview each id with
                                               every header (Show All Headers)
     msprintdrv queuedir run                   PrintPendingRequests(TRUE)
   Prints one line per call: "<id> rc=<rc> ezprint-runs=<n>". */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include <time.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/wait.h>

/* AMS_PRINT_PREVIEW and AMS_PRINT_HOLD come from ams.h, passed with -D by
   run-ezprinttest (ams.h itself clashes with the stubs below). */
#if !defined(AMS_PRINT_PREVIEW) || !defined(AMS_PRINT_HOLD) || !defined(AMS_PRINT_ALLHEADERS)
#error compile with -DAMS_PRINT_PREVIEW=n -DAMS_PRINT_HOLD=n -DAMS_PRINT_ALLHEADERS=n from ams.h
#endif

extern int MS_PrintMessage(char *DirName, char *id, int flags, char *printer);
extern int PrintPendingRequests(int MustPrint);

/* What msprint.o needs from the rest of the message server. */
char home[1025] = "";
char MeInFull[250] = "Pat Example";
char *DefaultPrinter = "testq";
int DelayPrinting = 0, AlwaysPrintImmediately = 0, MSDebugging = 0;
long mserrcode = 0;
char *ErrDebugString = "error %d %d %d\n";
int AMS_PrinterNamesInSpoolDirectories = 0, AMS_PrinterNamesInPrintcap = 0;
int numAMS_PrintSpoolDirectories = 0, numAMS_NamedValidPrinters = 0;
char **AMS_PrintSpoolDirectories = NULL, **AMS_NamedValidPrinters = NULL;
static char andrewpath[1025];

int QuickGetBodyFileName(char *DirName, char *id, char *FileName)
{
    sprintf(FileName, "%s/%s", DirName, id);
    return 0;
}
int RetryBodyFileName(char *FileName) { return -1; }
char *arpadate(void) { return "Tue, 14 Nov 2023 22:13:20 +0000 (UTC)\n"; }
char *AndrewDir(char *str)
{
    char *a = getenv("ANDREWDIR");

    snprintf(andrewpath, sizeof(andrewpath), "%s%s", a ? a : "", str);
    return andrewpath;
}
char *UnixError(int e) { return strerror(e); }
char *ap_Shorten(char *p) { return p; }
char *StripWhiteEnds(char *s) { return s; }
int lc2strncmp(char *a, char *b, int n) { return strncmp(a, b, n); }
int PrintQuotingFormatting(FILE *fp, char *t, char *f, int len) { return fwrite(t, 1, len, fp); }
int NonfatalBizarreError(char *text) { fprintf(stderr, "msprintdrv: %s\n", text); return 0; }
int errprintf(char *app, int type, char *log, char *id, char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    fprintf(stderr, "msprintdrv %s: ", app);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    return 0;
}
int dbgprintf(char *fmt, ...) { return 0; }
double getla(int i) { return 0.0; }
FILE *dbg_fopen(char *n, char *m) { return fopen(n, m); }
int dbg_fclose(FILE *f) { return fclose(f); }
int dbg_vfclose(FILE *f) { int r = fflush(f); return fclose(f) || r; }
int dbg_close(int fd) { return close(fd); }
DIR *dbg_opendir(char *n) { return opendir(n); }
void dbg_closedir(DIR *d) { closedir(d); }

static int Reap(void)
{
    int n = 0, st;

    while (wait(&st) > 0)
	n++;
    return n;
}

int main(int argc, char **argv)
{
    int i, rc, flags;

    if (argc < 3) {
	fprintf(stderr, "usage: msprintdrv queuedir msgdir print|preview|marked|preview-all id... | queuedir run\n");
	return 2;
    }
    snprintf(home, sizeof(home), "%s", argv[1]);
    if (strcmp(argv[2], "run") == 0) {
	rc = PrintPendingRequests(1);
	printf("run rc=%d ezprint-runs=%d\n", rc, Reap());
	return rc != 0;
    }
    if (argc < 5) {
	fprintf(stderr, "msprintdrv: no message ids\n");
	return 2;
    }
    for (i = 4; i < argc; i++) {
	if (strcmp(argv[3], "print") == 0)
	    flags = 0;
	else if (strcmp(argv[3], "preview") == 0)
	    flags = AMS_PRINT_PREVIEW;
	else if (strcmp(argv[3], "marked") == 0)
	    flags = AMS_PRINT_PREVIEW | (i + 1 < argc ? AMS_PRINT_HOLD : 0);
	else if (strcmp(argv[3], "preview-all") == 0)
	    flags = AMS_PRINT_PREVIEW | AMS_PRINT_ALLHEADERS;
	else {
	    fprintf(stderr, "msprintdrv: unknown mode %s\n", argv[3]);
	    return 2;
	}
	rc = MS_PrintMessage(argv[2], argv[i], flags, NULL);
	printf("%s rc=%d ezprint-runs=%d\n", argv[i], rc, Reap());
    }
    return 0;
}
