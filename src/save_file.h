/* Settings files written safely (src/portable.c): to "<path>.tmp", then
 * renamed over the old file, so a crash or power cut mid-save leaves the
 * old settings rather than an empty file. */
#ifndef BTECH_SAVE_FILE_H
#define BTECH_SAVE_FILE_H
#include <stdio.h>
#ifdef __cplusplus
extern "C" {
#endif
FILE *save_file_begin(const char *path);           /* NULL if it can't be written */
int   save_file_end(FILE *f, const char *path);    /* 1 = saved */
#ifdef __cplusplus
}
#endif
#endif
