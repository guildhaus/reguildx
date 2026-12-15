/* sdl3_profile.c -- the INI functions (GetPrivateProfileStringA / IntA, WritePrivateProfileStringA) on C stdio, which
   takes the game's ANSI paths as they are. Every call reads the file; a write rewrites it and keeps the rest as it
   was, the way Windows does: only the first of same-named sections counts, a line without '=' is no key, section and
   key names compare case-insensitively (ASCII), a value loses its surrounding blanks and one pair of matching quotes,
   a changed value replaces only what follows the '=', a new key goes after the section's last key, a new section at
   the end of the file, a deleted section loses the lines from its header to its last key, and the file ends with a
   line end. */
#include <stdio.h>
#include <SDL3/SDL.h>
#include "sdl3_profile.h"

typedef struct sdl3_INILINE {
  const char *start, *end, *next; /* the line, without and with its line end */
  const char *name, *name_end;    /* the trimmed section name or key; NULL when the line has neither */
  const char *raw, *raw_end;      /* a key's value: after the '=' up to the line's trailing blanks */
  const char *val, *val_end;      /* the value as read: trimmed, without its quotes */
  int section;
} sdl3_INILINE;

static int sdl3_IsBlank(char c) { return c == ' ' || c == '\t'; }

static const char *sdl3_TrimEnd(const char *s, const char *e) {
  while (e > s && sdl3_IsBlank(e[-1]))
    e--;
  return e;
}

static int sdl3_NameIs(const char *s, const char *e, const char *name) {
  size_t n = SDL_strlen(name);
  size_t i;
  if ((size_t)(e - s) != n)
    return 0;
  for (i = 0; i < n; i++)
    if (SDL_tolower((unsigned char)s[i]) != SDL_tolower((unsigned char)name[i]))
      return 0;
  return 1;
}

/* the file's text, NUL-terminated (an empty one when the file cannot be read) */
static char *sdl3_IniLoad(const char *file, size_t *len) {
  FILE *f = fopen(file, "rb");
  char *text = NULL;
  long n = 0;
  if (f && fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0) {
    text = (char *)SDL_malloc((size_t)n + 1);
    if (text && fread(text, 1, (size_t)n, f) != (size_t)n)
      n = 0;
  } else {
    n = 0;
  }
  if (f)
    fclose(f);
  if (!text)
    text = (char *)SDL_malloc(1);
  if (text)
    text[n] = 0;
  *len = (size_t)n;
  return text;
}

/* parses the line at p; 0 at the end of the text */
static int sdl3_IniLine(const char *p, sdl3_INILINE *l) {
  const char *s, *eq;
  if (!*p)
    return 0;
  l->start = p;
  while (*p && *p != '\r' && *p != '\n')
    p++;
  l->end = p;
  if (*p == '\r')
    p++;
  if (*p == '\n')
    p++;
  l->next = p;
  for (s = l->start; s < l->end && sdl3_IsBlank(*s); s++)
    ;
  l->section = 0;
  l->name = l->name_end = l->raw = l->raw_end = l->val = l->val_end = NULL;
  if (s == l->end || *s == ';')
    return 1;
  if (*s == '[') {
    const char *e = s + 1;
    while (e < l->end && *e != ']')
      e++;
    for (s++; s < e && sdl3_IsBlank(*s); s++)
      ;
    l->section = 1;
    l->name = s;
    l->name_end = sdl3_TrimEnd(s, e);
    return 1;
  }
  for (eq = s; eq < l->end && *eq != '='; eq++)
    ;
  if (eq == l->end)
    return 1;
  l->name = s;
  l->name_end = sdl3_TrimEnd(s, eq);
  l->raw = eq + 1;
  l->raw_end = sdl3_TrimEnd(l->raw, l->end);
  for (l->val = l->raw; l->val < l->raw_end && sdl3_IsBlank(*l->val); l->val++)
    ;
  l->val_end = l->raw_end;
  if (l->val_end - l->val >= 2 && (*l->val == '"' || *l->val == '\'') && l->val_end[-1] == *l->val) {
    l->val++;
    l->val_end--;
  }
  return 1;
}

/* appends a name to a double-NUL-terminated list; returns the new length (a name that does not fit is cut, and
   sets *full) */
static DWORD sdl3_IniList(LPSTR buf, DWORD size, DWORD at, const char *s, const char *e, int *full) {
  size_t n = (size_t)(e - s);
  if (*full)
    return at;
  if (at + n + 2 >= size) {
    *full = 1;
    if (at + 2 >= size)
      return at;
    n = size - at - 2;
  }
  SDL_memcpy(buf + at, s, n);
  buf[at + n] = 0;
  return at + (DWORD)n + 1;
}

DWORD sdl3_GetPrivateProfileStringA(LPCSTR app, LPCSTR key, LPCSTR def, LPSTR buf, DWORD size, LPCSTR file) {
  sdl3_INILINE l;
  const char *p, *v = NULL, *v_end = NULL;
  char *text;
  size_t len;
  int in = 0, seen = 0, full = 0;
  DWORD n = 0;

  if (!buf || !size)
    return 0;
  text = sdl3_IniLoad(file, &len);
  for (p = text ? text : ""; sdl3_IniLine(p, &l); p = l.next) {
    if (l.section) {
      if (in)
        break;
      in = app && !seen && sdl3_NameIs(l.name, l.name_end, app);
      seen |= in;
      if (!app)
        n = sdl3_IniList(buf, size, n, l.name, l.name_end, &full);
    } else if (in && l.name) {
      if (!key)
        n = sdl3_IniList(buf, size, n, l.name, l.name_end, &full);
      else if (sdl3_NameIs(l.name, l.name_end, key)) {
        v = l.val;
        v_end = l.val_end;
        break;
      }
    }
  }
  if (!app || !key) {
    SDL_free(text);
    if (full && size >= 2) {
      buf[size - 2] = buf[size - 1] = 0;
      return size - 2;
    }
    buf[full ? 0 : n] = 0;
    return full ? 0 : n;
  }
  if (!v) {
    v = def ? def : "";
    v_end = sdl3_TrimEnd(v, v + SDL_strlen(v));
  }
  n = (DWORD)(v_end - v);
  if (n > size - 1)
    n = size - 1;
  SDL_memmove(buf, v, n);
  buf[n] = 0;
  SDL_free(text);
  return n;
}

UINT sdl3_GetPrivateProfileIntA(LPCSTR app, LPCSTR key, INT def, LPCSTR file) {
  char buf[64], *p = buf;
  unsigned base = 10, value = 0, d;
  int neg = 0;

  if (!sdl3_GetPrivateProfileStringA(app, key, "", buf, sizeof(buf), file))
    return (UINT)def;
  if (*p == '+' || *p == '-')
    neg = *p++ == '-';
  if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
    base = 16, p += 2;
  else if (p[0] == '0' && (p[1] == 'o' || p[1] == 'O'))
    base = 8, p += 2;
  else if (p[0] == '0' && (p[1] == 'b' || p[1] == 'B'))
    base = 2, p += 2;
  for (;; p++) {
    if (*p >= '0' && *p <= '9')
      d = (unsigned)(*p - '0');
    else if (*p >= 'a' && *p <= 'f')
      d = (unsigned)(*p - 'a' + 10);
    else if (*p >= 'A' && *p <= 'F')
      d = (unsigned)(*p - 'A' + 10);
    else
      break;
    if (d >= base)
      break;
    value = value * base + d;
  }
  return neg ? 0u - value : value;
}

static char *sdl3_Put(char *o, const char *s, size_t n) {
  SDL_memcpy(o, s, n);
  return o + n;
}

BOOL sdl3_WritePrivateProfileStringA(LPCSTR app, LPCSTR key, LPCSTR str, LPCSTR file) {
  sdl3_INILINE l;
  const char *p, *from, *ins = NULL;
  char *text, *out, *o;
  size_t len, key_len, str_len, app_len;
  int in = 0, found = 0, hit = 0, ok = 1;
  FILE *f;

  if (!app || !file)
    return FALSE;
  text = sdl3_IniLoad(file, &len);
  if (!text)
    return FALSE;
  key_len = key ? SDL_strlen(key) : 0;
  str_len = str ? SDL_strlen(str) : 0;
  app_len = SDL_strlen(app);
  out = o = (char *)SDL_malloc(len + app_len + key_len + str_len + 16);
  if (!out) {
    SDL_free(text);
    return FALSE;
  }
  /* copies the text up to each change; from is the start of what is not copied yet */
  for (from = p = text; sdl3_IniLine(p, &l); p = l.next) {
    if (l.section) {
      in = !found && sdl3_NameIs(l.name, l.name_end, app);
      if (in) {
        found = 1;
        ins = l.next;
      }
      if (in && !key) {
        o = sdl3_Put(o, from, (size_t)(l.start - from));
        from = l.next;
      }
    } else if (in && l.name) {
      if (!key)
        from = l.next;
      else if (sdl3_NameIs(l.name, l.name_end, key)) {
        o = sdl3_Put(o, from, (size_t)((str ? l.raw : l.start) - from));
        o = sdl3_Put(o, str ? str : "", str_len);
        from = str ? l.raw_end : l.next;
        hit = 1;
        break;
      } else {
        ins = l.next;
      }
    }
  }
  if (key ? !str && !hit : !found) {
    SDL_free(out);
    SDL_free(text);
    return TRUE;
  }
  if (key && !hit) {
    if (!found)
      ins = text + len;
    o = sdl3_Put(o, from, (size_t)(ins - from));
    from = ins;
    if (o > out && o[-1] != '\n')
      *o++ = '\r', *o++ = '\n';
    if (!found) {
      *o++ = '[';
      o = sdl3_Put(o, app, app_len);
      *o++ = ']', *o++ = '\r', *o++ = '\n';
    }
    o = sdl3_Put(o, key, key_len);
    *o++ = '=';
    o = sdl3_Put(o, str, str_len);
    *o++ = '\r', *o++ = '\n';
  }
  o = sdl3_Put(o, from, (size_t)(text + len - from));
  if (o > out && o[-1] != '\n')
    *o++ = '\r', *o++ = '\n';
  f = fopen(file, "wb");
  if (!f || fwrite(out, 1, (size_t)(o - out), f) != (size_t)(o - out))
    ok = 0;
  if (f && fclose(f) != 0)
    ok = 0;
  SDL_free(out);
  SDL_free(text);
  return ok ? TRUE : FALSE;
}
