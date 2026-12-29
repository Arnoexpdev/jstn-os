#pragma once
#include "../online/service.h"
#include <cJSON.h>
#include <cstring>

namespace online {
inline const cJSON* property(const cJSON* parent, const char* name) {
  return parent ? cJSON_GetObjectItemCaseSensitive(parent, name) : nullptr;
}
inline const char* stringValue(const cJSON* parent, const char* name) {
  auto item = property(parent, name);
  return cJSON_IsString(item) && item->valuestring ? item->valuestring : "";
}
inline unsigned counter(const cJSON* parent, const char* name) {
  auto item = property(parent, name);
  return cJSON_IsNumber(item) && item->valueint > 0 ? unsigned(item->valueint) : 0;
}
inline void appendText(Reply& r, size_t& n, const char* source) {
  for (const auto* p = reinterpret_cast<const unsigned char*>(source); *p; ++p) {
    if (n == maxAnswer) { r.limited = true; break; }
    if ((*p & 0xc0) == 0x80) continue;
    r.answer[n++] = *p >= 127 ? '?' : *p < 32 && *p != '\n' ? ' ' : char(*p);
  }
  r.answer[n] = 0;
}
inline void decodeGemini(const cJSON* root, int status, Reply& r) {
  if (status != 200) {
    if (status == 429) r.error = "Gemini quota. Check AI Studio.";
    else if (status == 401 || status == 403) r.error = "Check Gemini key or access";
    else if (status == 404) r.error = "Gemini model unavailable";
    else if (status == 400) r.error = "Check Gemini key or request";
    else r.error = "Gemini request failed";
    return;
  }
  auto usage = property(root, "usageMetadata");
  if (cJSON_IsNumber(property(usage, "promptTokenCount"))) {
    r.accounted = true;
    r.tokens.input = counter(usage, "promptTokenCount");
    r.tokens.cached = counter(usage, "cachedContentTokenCount");
    r.tokens.output = uint64_t(counter(usage, "candidatesTokenCount")) + counter(usage, "thoughtsTokenCount");
  }
  if (*stringValue(property(root, "promptFeedback"), "blockReason")) {
    r.error = "Gemini blocked this prompt";
    return;
  }
  auto candidates = property(root, "candidates");
  auto first = cJSON_IsArray(candidates) ? cJSON_GetArrayItem(candidates, 0) : nullptr;
  const char* finish = stringValue(first, "finishReason");
  r.limited = !std::strcmp(finish, "MAX_TOKENS");
  if (!r.limited && std::strcmp(finish, "STOP")) {
    r.error = !std::strcmp(finish, "SAFETY") ? "Gemini blocked this reply" : "No completed response";
    return;
  }
  auto content = property(first, "content");
  auto parts = property(content, "parts");
  size_t n = 0;
  if (!std::strcmp(stringValue(content, "role"), "model") && cJSON_IsArray(parts)) {
    const cJSON* part;
    cJSON_ArrayForEach(part, parts) {
      if (!cJSON_IsTrue(property(part, "thought"))) appendText(r, n, stringValue(part, "text"));
    }
  }
  if (!n) r.error = r.limited ? "Token limit. Try a shorter ask." : "No text in response";
}
inline void decode(const cJSON* root, int status, Reply& r) {
  const char* code = stringValue(property(root, "error"), "code");
  if (status == 401 || status == 403) { r.error = "Check API key or access"; return; }
  if (status == 429) {
    r.error = std::strstr(code, "credit") || std::strstr(code, "quota") ? "Check API credit balance" :
              std::strstr(code, "spend") ? "API spend limit reached" : "Rate limit. Try later.";
    return;
  }
  if (status != 200) { r.error = status == 404 ? "Model unavailable" : "API request failed"; return; }
  auto usage = property(root, "usage");
  if (cJSON_IsNumber(property(usage, "input_tokens")) && cJSON_IsNumber(property(usage, "output_tokens"))) {
    r.accounted = true;
    r.tokens.input = counter(usage, "input_tokens");
    r.tokens.output = counter(usage, "output_tokens");
    auto detail = property(usage, "input_tokens_details");
    r.tokens.cached = counter(detail, "cached_tokens");
    r.tokens.writes = counter(detail, "cache_write_tokens");
    if (r.tokens.cached + r.tokens.writes > r.tokens.input) r.tokens.cached = r.tokens.writes = 0;
  }
  r.limited = !std::strcmp(stringValue(root, "status"), "incomplete");
  if (!r.limited && std::strcmp(stringValue(root, "status"), "completed")) {
    r.error = "No completed response";
    return;
  }
  size_t n = 0;
  const cJSON *item, *part;
  cJSON_ArrayForEach(item, property(root, "output")) {
    if (std::strcmp(stringValue(item, "type"), "message") ||
        std::strcmp(stringValue(item, "role"), "assistant")) continue;
    cJSON_ArrayForEach(part, property(item, "content")) {
      const char* type = stringValue(part, "type");
      const char* source = !std::strcmp(type, "output_text") ? stringValue(part, "text") :
                           !std::strcmp(type, "refusal") ? stringValue(part, "refusal") : "";
      if (*source && n && n < maxAnswer) r.answer[n++] = '\n';
      appendText(r, n, source);
    }
  }
  r.answer[n] = 0;
  if (!n) r.error = "No text in response";
}
inline void parse(const char* body, int status, Reply& reply, Provider provider = Provider::openai) {
  cJSON* root = cJSON_ParseWithOpts(body, nullptr, true);
  if (provider == Provider::gemini) decodeGemini(root, status, reply);
  else decode(root, status, reply);
  cJSON_Delete(root);
}
}
