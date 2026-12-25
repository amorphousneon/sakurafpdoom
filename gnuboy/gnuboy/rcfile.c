


#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "defs.h"
#include "rc.h"
#include "hw.h"
#include "path.h"


char *rcpath;

int rc_sourcefile(char *filename)
{
	FILE *f;
	char *name;
	char line[256], *p;

	name = path_search(filename, "r", rcpath);
	f = fopen(name, "r");
	if (!f) return -1;

#ifdef EMBEDDED
	int a = 0;
	while (a != EOF) {
		int i = 0, skip = 0;
		for (;;) {
			a = fgetc(f);
			if (a == EOF || a == '\n' || a == '\r') break;
			if (a == '#') skip = 1;
			if (!skip && i < sizeof(line) - 1) line[i++] = a;
		}
		if (!i) continue;
		line[i] = 0;
#else
	for (;;)
	{
		if (feof(f)) break;
		fgets(line, sizeof line, f);
		if ((p = strpbrk(line, "#\r\n")))
			*p = 0;
#endif
		rc_command(line);
	}
	fclose(f);
	return 0;
}


rcvar_t rcfile_exports[] =
{
	RCV_STRING("rcpath", &rcpath, "path to look for gnuboy.rc"),
	RCV_END
};


