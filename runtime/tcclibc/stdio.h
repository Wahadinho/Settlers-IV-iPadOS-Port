#ifndef S2R_STDIO_H
#define S2R_STDIO_H
#include <stddef.h>
#include <stdarg.h>
typedef struct FILE FILE;
#define EOF (-1)
FILE *fopen(const char *, const char *);
int fclose(FILE *);
int fflush(FILE *);
int fprintf(FILE *, const char *, ...);
int fscanf(FILE *, const char *, ...);
char *fgets(char *, int, FILE *);
int fputs(const char *, FILE *);
size_t fread(void *, size_t, size_t, FILE *);
size_t fwrite(const void *, size_t, size_t, FILE *);
int snprintf(char *, size_t, const char *, ...);
int vsnprintf(char *, size_t, const char *, va_list);
int sscanf(const char *, const char *, ...);
#endif
