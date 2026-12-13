//#include <stdlib.h>
#include <stdbool.h>
#include <stddef.h>

char *strcpy(char *dest, const char *src, size_t max_len);
int strlen(char *str);
bool strequal(char* str1, char *str2);
int strcmp(const char *s1, const char *s2);
char intToChar(int i);
void intToStr(int number, int strSize, char *str);
char *removeMultipleSpaces(const char *src, char *dest);
const char *searchSubstring(const char *haystack, const char* needle);
