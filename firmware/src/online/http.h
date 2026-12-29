#pragma once
#include "service.h"
#include <cstdlib>
#include <cctype>
#include <ctime>

namespace online {
constexpr unsigned bodyCapacity = 20480;
inline const char* host(Provider provider) {
  return provider == Provider::gemini ? "generativelanguage.googleapis.com" : "api.openai.com";
}
// The pinned SDK checks the chain and hostname but lacks MBEDTLS_HAVE_TIME_DATE.
// Check every peer certificate against UTC before writing the authorization header.
template<class Certificate>
bool validDates(const Certificate* cert, const std::tm& now) {
  if (!cert || now.tm_year < 125) return false;
  const auto stamp = [](int y, int month, int day, int h, int min, int sec) {
    return ((((int64_t(y)*100+month)*100+day)*100+h)*100+min)*100+sec;
  };
  const auto date = [&](const decltype(cert->valid_from)& d) {
    return stamp(d.year,d.mon,d.day,d.hour,d.min,d.sec);
  };
  const auto utc = stamp(now.tm_year+1900,now.tm_mon+1,now.tm_mday,now.tm_hour,now.tm_min,now.tm_sec);
  for (; cert; cert = cert->next)
    if (utc < date(cert->valid_from) || utc > date(cert->valid_to)) return false;
  return true;
}
inline bool validKey(Provider provider, const char* key) {
  const size_t length = std::strlen(key);
  if (length < 20 || length > 256) return false;
  if (provider == Provider::gemini) {
    if (std::strncmp(key, "AIza", 4) && std::strncmp(key, "AQ.", 3)) return false;
  } else if (provider != Provider::openai || std::strncmp(key, "sk-", 3)) return false;
  for (; *key; ++key)
    if (!std::isalnum(static_cast<unsigned char>(*key)) && *key != '-' && *key != '_' &&
        !(provider == Provider::gemini && *key == '.')) return false;
  return true;
}
template<size_t N>
bool requestHeader(char (&out)[N], Provider provider, const char* key, size_t length) {
  if (!validKey(provider, key) || length >= bodyCapacity) return false;
  const bool google = provider == Provider::gemini;
  const int n = std::snprintf(out, N,
      "POST %s HTTP/1.1\r\nHost: %s\r\n%s%s\r\n"
      "Content-Type: application/json\r\nAccept: application/json\r\nAccept-Encoding: identity\r\n"
      "Content-Length: %u\r\nConnection: close\r\n\r\n",
      google ? "/v1beta/models/gemini-3.1-flash-lite:generateContent" : "/v1/responses",
      host(provider), google ? "x-goog-api-key: " : "Authorization: Bearer ", key, unsigned(length));
  return n > 0 && size_t(n) < N;
}
inline bool requestBody(char (&out)[bodyCapacity], Provider provider, const Thread& thread, const char* prompt) {
  if (!valid(thread) || std::strlen(prompt) > maxPrompt) return false;
  const bool google = provider == Provider::gemini;
  size_t n = 0;
  auto put = [&](const char* s) {
    size_t size = std::strlen(s);
    if (n + size >= sizeof(out)) return false;
    std::memcpy(out+n, s, size+1);
    n += size;
    return true;
  };
  auto message = [&](const char* text, bool user) {
    if (!put("{\"role\":\"") || !put(user ? "user" : google ? "model" : "assistant") ||
        !put(google ? "\",\"parts\":[{\"text\":\"" : "\",\"content\":\"")) return false;
    for (; *text; ++text) {
      if (n+2 >= sizeof(out)) return false;
      if (*text == '"' || *text == '\\' || *text == '\n') out[n++] = '\\';
      out[n++] = *text == '\n' ? 'n' : (*text < 32 ? ' ' : *text);
    }
    return put(google ? "\"}]}" : "\"}");
  };
  if (!put(google ? "{\"generationConfig\":{\"maxOutputTokens\":256},"
                    "\"systemInstruction\":{\"parts\":[{\"text\":\"" :
                    "{\"model\":\"gpt-6-luna\",\"store\":false,\"max_output_tokens\":256,"
                    "\"reasoning\":{\"effort\":\"none\"},\"instructions\":\"") ||
      !put("Give concise plain text answers for a small e-paper phone. "
           "Use basic ASCII. No Markdown. Aim for 100 words or fewer.") ||
      !put(google ? "\"}]},\"contents\":[" : "\",\"input\":[")) return false;
  for (unsigned i = 0; i < thread.count; ++i) {
    if (!message(thread.pair[i].question, true) || !put(",") ||
        !message(thread.pair[i].answer, false) || !put(",")) return false;
  }
  return message(prompt, true) && put("]}");
}
inline bool same(const char* a, const char* b) {
  while (*a && *b && std::tolower(static_cast<unsigned char>(*a)) == *b) { ++a; ++b; }
  return !*a && !*b;
}
template<size_t N>
inline void field(char (&out)[N], const char* in) {
  size_t n = std::strlen(in);
  if (n >= N) return;
  for (unsigned i = 0; i < n; ++i)
    if (!std::isalnum(static_cast<unsigned char>(in[i])) && in[i] != '.') return;
  std::memcpy(out, in, n+1);
}
// Strictly framed HTTP/1.1, no redirects, compression or connection reuse.
// Read returns a positive byte count or a terminal error.
template<class Read>
int receive(Read read, char (&out)[bodyCapacity], Limits& limits) {
  char line[1024];
  size_t used = 0;
  auto nextLine = [&]() {
    unsigned n = 0;
    while (n < sizeof(line)-1) {
      if (read(line+n, 1) != 1 || !line[n]) return false;
      if (line[n] == '\n') {
        if (!n || line[n-1] != '\r') return false;
        line[n-1] = 0;
        return true;
      }
      ++n;
    }
    return false;
  };
  int status = 0;
  if (!nextLine() || std::sscanf(line, "HTTP/1.%*d %d", &status) != 1 || status < 200) return 0;
  bool chunked = false, known = false;
  unsigned long length = 0;
  for (unsigned i = 0; ; ++i) {
    if (i >= 96 || !nextLine()) return 0;
    if (!line[0]) break;
    char* value = std::strchr(line, ':');
    if (!value) return 0;
    *value++ = 0;
    while (*value == ' ' || *value == '\t') ++value;
    if (same(line, "transfer-encoding")) {
      if (!same(value, "chunked") || chunked || known) return 0;
      chunked = true;
    } else if (same(line, "content-length")) {
      char* end;
      length = std::strtoul(value, &end, 10);
      if (known || chunked || !*value || *end) return 0;
      known = true;
    } else if (same(line, "x-ratelimit-remaining-requests")) field(limits.requests, value);
    else if (same(line, "x-ratelimit-remaining-tokens")) field(limits.tokens, value);
    else if (same(line, "x-ratelimit-limit-requests")) field(limits.requestMax, value);
    else if (same(line, "x-ratelimit-limit-tokens")) field(limits.tokenMax, value);
    else if (same(line, "x-ratelimit-reset-requests")) field(limits.resetRequests, value);
    else if (same(line, "x-ratelimit-reset-tokens")) field(limits.resetTokens, value);
  }
  if (!known && !chunked) return 0;
  do {
    if (chunked) {
      if (!nextLine()) return 0;
      char* end;
      length = std::strtoul(line, &end, 16);
      if (end == line || (*end && *end != ';')) return 0;
      if (!length) {
        if (!nextLine() || line[0]) return 0;
        break;
      }
    }
    if (length >= sizeof(out) - used) return 0;
    while (length) {
      int n = read(out + used, length);
      if (n <= 0 || size_t(n) > length) return 0;
      used += n;
      length -= n;
    }
    if (chunked && (!nextLine() || *line)) return 0;
  } while (chunked);
  if (std::memchr(out, 0, used)) return 0;
  out[used] = 0;
  return status;
}
}
