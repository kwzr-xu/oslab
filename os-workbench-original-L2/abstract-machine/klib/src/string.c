#include <klib.h>
#include <klib-macros.h>
#include <stdint.h>

#if !defined(__ISA_NATIVE__) || defined(__NATIVE_USE_KLIB__)

size_t strlen(const char *s) {
  size_t len=0;
  while(s[len]!='\0') len++;
  return len;
}

char *strcpy(char *dst, const char *src) {
  size_t i;
  for (i = 0; src[i] != '\0'; i++)
    dst[i] = src[i];
  dst[i] = '\0';
  return dst;
}

char *strncpy(char *dst, const char *src, size_t n) {
  size_t i;
  for (i = 0; i < n && src[i] != '\0'; i++)
    dst[i] = src[i];
  for ( ; i < n; i++)
    dst[i] = '\0';
  return dst;
}

char *strcat(char *dst, const char *src) {
  size_t dest_len = strlen(dst);
  size_t i;
  for (i = 0 ; src[i] != '\0' ; i++)
    dst[dest_len + i] = src[i];
  dst[dest_len + i] = '\0';
  return dst;
}

int strcmp(const char *s1, const char *s2) {
  size_t i;
  for(i=0; s1[i]!='\0' && s2[i]!='\0'; i++)
    if((unsigned char)s1[i] < (unsigned char)s2[i]) return -1;
    else 
    if((unsigned char)s1[i] > (unsigned char)s2[i]) return  1;
  if(s1[i]!='\0' && s2[i]=='\0')
    return 1;
  else if(s1[i]=='\0' && s2[i]!='\0')
    return -1;
  else return 0;
}

int strncmp(const char *s1, const char *s2, size_t n) {
  size_t i;
  for(i = 0; s1[i]!='\0' && s2[i]!='\0' && i < n ; i++)
    if(s1[i ]< s2[i]) return -1;
    else if(s1[i] > s2[i]) return 1;
  if(i==n) return 0;
  if(s1[i]!='\0' && s2[i]=='\0')
    return 1;
  else if(s1[i]=='\0' && s2[i]!='\0')
    return -1;
  else return 0;
}

void *memset(void *s, int c, size_t n) {
  size_t i;
  unsigned char* ptr = (unsigned char*) s;
  for(i=0; i < n; i++){
    *ptr = (unsigned char) c;
    ptr++;
  }
  return s;
}

void *memmove(void *dst, const void *src, size_t n) {
  char* d = (char*) dst;
  const char* s = (const char*) src;
  if(d<s) 
    while(n--) *d++ = *s++;
  else if(d>s)
    while(n--) *(d+n) = *(s+n);
  return dst;
}

void *memcpy(void *out, const void *in, size_t n) {
  char* d = (char*) out;
  const char* s = (const char*) in;
  while(n--) *d++ = *s++;
  return out;
}

int memcmp(const void *s1, const void *s2, size_t n) {
  size_t i;
  const unsigned char* str1 = (const unsigned char*) s1;
  const unsigned char* str2 = (const unsigned char*) s2;
  for(i=0; i < n; i++)
    if((unsigned char)str1[i] < (unsigned char)str2[i]) return -1;
    else 
    if((unsigned char)str1[i] > (unsigned char)str2[i]) return  1;
  return 0;
}

#endif
