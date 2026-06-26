#include "cork/compat.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>

uint32_t cork_compat_next_pow2(uint32_t v) {
    v--;
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;
    return v + 1;
}

int cork_compat_strcasecmp(const char *a, const char *b) {
    if (!a && !b) return 0;
    if (!a) return -1;
    if (!b) return 1;
    while (*a && *b) {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++; b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

int cork_compat_strncasecmp(const char *a, const char *b, uint32_t n) {
    if (n == 0) return 0;
    if (!a && !b) return 0;
    if (!a) return -1;
    if (!b) return 1;
    while (n > 0 && *a && *b) {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++; b++; n--;
    }
    if (n == 0) return 0;
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

char *cork_compat_strlcpy(char *dst, const char *src, uint32_t n) {
    if (!dst || n == 0) return dst;
    if (!src) { *dst = '\0'; return dst; }
    uint32_t i;
    for (i = 0; i < n - 1 && src[i]; i++) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
    return dst;
}

char *cork_compat_strlcat(char *dst, const char *src, uint32_t n) {
    if (!dst || n == 0) return dst;
    if (!src) return dst;
    uint32_t dst_len = (uint32_t)strlen(dst);
    uint32_t i;
    for (i = 0; i < n - dst_len - 1 && src[i]; i++) {
        dst[dst_len + i] = src[i];
    }
    dst[dst_len + i] = '\0';
    return dst;
}

int cork_compat_snprintf(char *buf, uint32_t n, const char *fmt, ...) {
    int result;
    va_list ap;
    va_start(ap, fmt);
    result = vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return result;
}

int cork_compat_vsnprintf(char *buf, uint32_t n, const char *fmt, va_list ap) {
    return vsnprintf(buf, n, fmt, ap);
}

uint32_t cork_compat_utf8_decode(const uint8_t *input, uint32_t *codepoint) {
    if (!input || !codepoint) return 0;

    uint8_t lead = input[0];
    if (lead < 0x80) {
        *codepoint = lead;
        return 1;
    } else if ((lead & 0xE0) == 0xC0) {
        if (!(input[1] & 0xC0)) return 0;
        *codepoint = ((uint32_t)(lead & 0x1F) << 6) | (uint32_t)(input[1] & 0x3F);
        return 2;
    } else if ((lead & 0xF0) == 0xE0) {
        if (!(input[1] & 0xC0) || !(input[2] & 0xC0)) return 0;
        *codepoint = ((uint32_t)(lead & 0x0F) << 12) |
                     ((uint32_t)(input[1] & 0x3F) << 6) |
                     (uint32_t)(input[2] & 0x3F);
        return 3;
    } else if ((lead & 0xF8) == 0xF0) {
        if (!(input[1] & 0xC0) || !(input[2] & 0xC0) || !(input[3] & 0xC0)) return 0;
        *codepoint = ((uint32_t)(lead & 0x07) << 18) |
                     ((uint32_t)(input[1] & 0x3F) << 12) |
                     ((uint32_t)(input[2] & 0x3F) << 6) |
                     (uint32_t)(input[3] & 0x3F);
        return 4;
    }

    return 0;
}

uint32_t cork_compat_utf8_encode(uint32_t codepoint, uint8_t *output) {
    if (!output) return 0;

    if (codepoint < 0x80) {
        output[0] = (uint8_t)codepoint;
        return 1;
    } else if (codepoint < 0x800) {
        output[0] = (uint8_t)(0xC0 | (codepoint >> 6));
        output[1] = (uint8_t)(0x80 | (codepoint & 0x3F));
        return 2;
    } else if (codepoint < 0x10000) {
        output[0] = (uint8_t)(0xE0 | (codepoint >> 12));
        output[1] = (uint8_t)(0x80 | ((codepoint >> 6) & 0x3F));
        output[2] = (uint8_t)(0x80 | (codepoint & 0x3F));
        return 3;
    } else if (codepoint < 0x110000) {
        output[0] = (uint8_t)(0xF0 | (codepoint >> 18));
        output[1] = (uint8_t)(0x80 | ((codepoint >> 12) & 0x3F));
        output[2] = (uint8_t)(0x80 | ((codepoint >> 6) & 0x3F));
        output[3] = (uint8_t)(0x80 | (codepoint & 0x3F));
        return 4;
    }

    return 0;
}

static const char b64_table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

uint32_t cork_compat_base64_encode(const uint8_t *input, uint32_t input_len, char *output, uint32_t output_len) {
    uint32_t needed = ((input_len + 2) / 3) * 4;
    if (output_len < needed + 1) return 0;
    uint32_t i = 0, o = 0;
    while (i < input_len) {
        uint32_t remaining = input_len - i;
        uint32_t a = input[i++];
        uint32_t b = remaining > 1 ? input[i++] : 0;
        uint32_t c = remaining > 2 ? input[i++] : 0;
        output[o++] = b64_table[(a >> 2) & 0x3F];
        output[o++] = b64_table[((a << 4) | (b >> 4)) & 0x3F];
        output[o++] = remaining > 1 ? b64_table[((b << 2) | (c >> 6)) & 0x3F] : '=';
        output[o++] = remaining > 2 ? b64_table[c & 0x3F] : '=';
    }
    output[o] = '\0';
    return o;
}

uint32_t cork_compat_base64_decode(const char *input, uint32_t input_len, uint8_t *output, uint32_t output_len) {
    static signed char b64_rev[256] = {-1};
    if (b64_rev[0] == -1) {
        for (int i = 0; i < 64; i++) b64_rev[(int)b64_table[i]] = (signed char)i;
        b64_rev['='] = 0;
    }
    uint32_t o = 0;
    for (uint32_t i = 0; i < input_len && output_len > 0; i += 4) {
        uint8_t a = i < input_len ? (uint8_t)b64_rev[(int)input[i]] : 0;
        uint8_t b = i+1 < input_len ? (uint8_t)b64_rev[(int)input[i+1]] : 0;
        uint8_t c = i+2 < input_len ? (uint8_t)b64_rev[(int)input[i+2]] : 0;
        uint8_t d = i+3 < input_len ? (uint8_t)b64_rev[(int)input[i+3]] : 0;
        if (o < output_len) output[o++] = (a << 2) | (b >> 4);
        if (o < output_len && input[i+2] != '=') output[o++] = (b << 4) | (c >> 2);
        if (o < output_len && input[i+3] != '=') output[o++] = (c << 6) | d;
    }
    return o;
}

uint32_t cork_compat_hex_encode(const uint8_t *input, uint32_t input_len, char *output, uint32_t output_len) {
    static const char hex[] = "0123456789abcdef";
    if (output_len < input_len * 2 + 1) return 0;
    for (uint32_t i = 0; i < input_len; i++) {
        output[i*2] = hex[(input[i] >> 4) & 0xF];
        output[i*2+1] = hex[input[i] & 0xF];
    }
    output[input_len * 2] = '\0';
    return input_len * 2;
}

uint32_t cork_compat_hex_decode(const char *input, uint32_t input_len, uint8_t *output, uint32_t output_len) {
    uint32_t o = 0;
    for (uint32_t i = 0; i + 1 < input_len && o < output_len; i += 2) {
        uint8_t hi = 0, lo = 0;
        char c = input[i];
        if (c >= '0' && c <= '9') hi = c - '0';
        else if (c >= 'a' && c <= 'f') hi = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') hi = c - 'A' + 10;
        c = input[i+1];
        if (c >= '0' && c <= '9') lo = c - '0';
        else if (c >= 'a' && c <= 'f') lo = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') lo = c - 'A' + 10;
        output[o++] = (hi << 4) | lo;
    }
    return o;
}

bool cork_compat_is_valid_utf8(const uint8_t *data, uint32_t len) {
    uint32_t cp;
    for (uint32_t i = 0; i < len; ) {
        uint32_t consumed = cork_compat_utf8_decode(data + i, &cp);
        if (consumed == 0 || i + consumed > len) return false;
        i += consumed;
    }
    return true;
}

uint32_t cork_compat_utf8_strlen(const uint8_t *data, uint32_t len) {
    uint32_t count = 0;
    uint32_t cp;
    for (uint32_t i = 0; i < len; ) {
        uint32_t consumed = cork_compat_utf8_decode(data + i, &cp);
        if (consumed == 0) break;
        i += consumed;
        count++;
    }
    return count;
}

uint32_t cork_compat_url_decode(const char *input, uint32_t input_len, char *output, uint32_t output_len) {
    uint32_t o = 0;
    for (uint32_t i = 0; i < input_len && o < output_len; i++) {
        if (input[i] == '%' && i + 2 < input_len) {
            uint8_t hi = 0, lo = 0;
            char c = input[i+1];
            if (c >= '0' && c <= '9') hi = c - '0';
            else if (c >= 'a' && c <= 'f') hi = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') hi = c - 'A' + 10;
            c = input[i+2];
            if (c >= '0' && c <= '9') lo = c - '0';
            else if (c >= 'a' && c <= 'f') lo = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') lo = c - 'A' + 10;
            output[o++] = (char)((hi << 4) | lo);
            i += 2;
        } else if (input[i] == '+') {
            output[o++] = ' ';
        } else {
            output[o++] = input[i];
        }
    }
    return o;
}

uint32_t cork_compat_url_encode(const char *input, uint32_t input_len, char *output, uint32_t output_len) {
    static const char hex[] = "0123456789ABCDEF";
    uint32_t o = 0;
    for (uint32_t i = 0; i < input_len && o < output_len; i++) {
        uint8_t c = (uint8_t)input[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            output[o++] = (char)c;
        } else if (c == ' ') {
            output[o++] = '+';
        } else {
            if (o + 3 > output_len) break;
            output[o++] = '%';
            output[o++] = hex[(c >> 4) & 0xF];
            output[o++] = hex[c & 0xF];
        }
    }
    return o;
}

uint32_t cork_compat_escape_json(const char *input, uint32_t input_len, char *output, uint32_t output_len) {
    uint32_t o = 0;
    for (uint32_t i = 0; i < input_len && o < output_len; i++) {
        uint8_t c = (uint8_t)input[i];
        switch (c) {
            case '"': if (o+2 > output_len) break; output[o++] = '\\'; output[o++] = '"'; break;
            case '\\': if (o+2 > output_len) break; output[o++] = '\\'; output[o++] = '\\'; break;
            case '\n': if (o+2 > output_len) break; output[o++] = '\\'; output[o++] = 'n'; break;
            case '\r': if (o+2 > output_len) break; output[o++] = '\\'; output[o++] = 'r'; break;
            case '\t': if (o+2 > output_len) break; output[o++] = '\\'; output[o++] = 't'; break;
            default:
                if (c < 0x20) {
                    if (o+6 > output_len) break;
                    output[o++] = '\\'; output[o++] = 'u'; output[o++] = '0'; output[o++] = '0';
                    output[o++] = "0123456789abcdef"[c >> 4];
                    output[o++] = "0123456789abcdef"[c & 0xF];
                } else {
                    output[o++] = (char)c;
                }
                break;
        }
    }
    return o;
}

uint32_t cork_compat_escape_html(const char *input, uint32_t input_len, char *output, uint32_t output_len) {
    uint32_t o = 0;
    for (uint32_t i = 0; i < input_len && o < output_len; i++) {
        uint8_t c = (uint8_t)input[i];
        switch (c) {
            case '&': if (o+5 > output_len) break; memcpy(output+o, "&amp;", 5); o+=5; break;
            case '<': if (o+4 > output_len) break; memcpy(output+o, "&lt;", 4); o+=4; break;
            case '>': if (o+4 > output_len) break; memcpy(output+o, "&gt;", 4); o+=4; break;
            case '"': if (o+6 > output_len) break; memcpy(output+o, "&quot;", 6); o+=6; break;
            case '\'': if (o+5 > output_len) break; memcpy(output+o, "&#39;", 5); o+=5; break;
            default: output[o++] = (char)c; break;
        }
    }
    return o;
}

uint32_t cork_compat_base64_encode_len(uint32_t input_len) {
    return ((input_len + 2) / 3) * 4;
}

uint32_t cork_compat_base64_decode_len(const char *input, uint32_t input_len) {
    uint32_t len = (input_len / 4) * 3;
    if (input_len > 0 && input[input_len - 1] == '=') len--;
    if (input_len > 1 && input[input_len - 2] == '=') len--;
    return len;
}

bool cork_compat_is_base64(const char *input, uint32_t input_len) {
    for (uint32_t i = 0; i < input_len; i++) {
        char c = input[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '+' || c == '/' || c == '='))
            return false;
    }
    return input_len % 4 == 0;
}

bool cork_compat_is_hex(const char *input, uint32_t input_len) {
    for (uint32_t i = 0; i < input_len; i++) {
        char c = input[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
            return false;
    }
    return true;
}

uint32_t cork_compat_escape_csv(const char *input, uint32_t input_len, char *output, uint32_t output_len) {
    uint32_t o = 0;
    bool needs_quoting = false;
    for (uint32_t i = 0; i < input_len; i++) {
        char c = input[i];
        if (c == ',' || c == '"' || c == '\n' || c == '\r') { needs_quoting = true; break; }
    }
    if (needs_quoting) {
        if (o < output_len) output[o++] = '"';
        for (uint32_t i = 0; i < input_len && o < output_len; i++) {
            if (input[i] == '"') { if (o+1 < output_len) output[o++] = '"'; }
            if (o < output_len) output[o++] = input[i];
        }
        if (o < output_len) output[o++] = '"';
    } else {
        for (uint32_t i = 0; i < input_len && o < output_len; i++) {
            output[o++] = input[i];
        }
    }
    return o;
}

int cork_compat_memicmp(const void *a, const void *b, uint32_t len) {
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;
    for (uint32_t i = 0; i < len; i++) {
        int ca = tolower(pa[i]);
        int cb = tolower(pb[i]);
        if (ca != cb) return ca - cb;
    }
    return 0;
}

uint32_t cork_compat_strreplace(char *buf, uint32_t buf_len, const char *str, const char *old, const char *new_str) {
    (void)buf; (void)buf_len; (void)str; (void)old; (void)new_str;
    return 0;
}



/* end of compat.c */
