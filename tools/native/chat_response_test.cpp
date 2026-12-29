#include "platform/chat_response.h"
#include "online/http.h"
#include <cassert>
#include <string>

void gemini() {
  using namespace online;
  const auto google = Provider::gemini;
  const auto openai = Provider::openai;
  char body[bodyCapacity], header[600];
  Thread t{};
  t.count = t.sequence = 1;
  std::strcpy(t.title,"First");
  std::strcpy(t.pair[0].question,"First?");
  std::strcpy(t.pair[0].answer,"One\n\"Two\"");
  const char* prompt = "Next\\question?";
  assert(requestBody(body, google, t, prompt));
  auto request = cJSON_ParseWithOpts(body, nullptr, true);
  assert(request && !property(request,"input") && !property(request,"model"));
  assert(counter(property(request,"generationConfig"),"maxOutputTokens")==256);
  auto text = [](const cJSON* item) {
    return stringValue(cJSON_GetArrayItem(property(item,"parts"),0),"text");
  };
  assert(*text(property(request,"systemInstruction")));
  auto contents = property(request,"contents");
  assert(cJSON_GetArraySize(contents)==3);
  for (int i=0;i<3;++i) {
    auto item=cJSON_GetArrayItem(contents,i);
    assert(!std::strcmp(stringValue(item,"role"),i==1 ? "model" : "user"));
    assert(!std::strcmp(text(item),i==0 ? t.pair[0].question : i==1 ? t.pair[0].answer : prompt));
  }
  cJSON_Delete(request);
  t.count = turns;
  for (auto& pair : t.pair) {
    std::memset(pair.question, '"', maxPrompt);
    std::memset(pair.answer, '\\', maxAnswer);
  }
  for (auto p : {google,openai}) {
    assert(requestBody(body,p,t,t.pair[0].question));
    auto full = cJSON_ParseWithOpts(body,nullptr,true);
    assert(full && cJSON_GetArraySize(property(full,p==google?"contents":"input"))==2*turns+1);
    cJSON_Delete(full);
    assert(!requestBody(body,p,t,std::string(maxPrompt+1,'q').c_str()));
  }
  const auto gkey = "AQ." + std::string(253,'g');
  const auto okey = "sk-" + std::string(253,'o');
  assert(requestHeader(header,google,gkey.c_str(),std::strlen(body)));
  assert(std::strstr(header,"POST /v1beta/models/gemini-3.1-flash-lite:generateContent HTTP/1.1\r\n"
                            "Host: generativelanguage.googleapis.com\r\nx-goog-api-key: AQ.") == header);
  assert(!std::strstr(header,"Authorization") && !std::strstr(header,"?key="));
  assert(requestHeader(header,openai,okey.c_str(),42));
  assert(std::strstr(header,"POST /v1/responses HTTP/1.1\r\nHost: api.openai.com\r\nAuthorization: Bearer sk-")==header);
  assert(!std::strstr(header,"x-goog") && std::strstr(header,"Content-Length: 42\r\n"));
  assert(!requestHeader(header,google,okey.c_str(),42) && !requestHeader(header,openai,gkey.c_str(),42));
  assert(!requestHeader(header,google,"AIza-unsafe-long-key\r\nInjected",42));
  Reply ok;
  parse(R"({
    "candidates":[{"finishReason":"STOP","content":{"role":"model","parts":[
      {"thought":true,"text":"hidden"},{"text":"Hello "},{"text":"world\n\u2603"}]}},
      {"finishReason":"STOP","content":{"role":"model","parts":[{"text":"alternate"}]}}],
    "usageMetadata":{"promptTokenCount":120,"cachedContentTokenCount":42,
                     "candidatesTokenCount":12,"thoughtsTokenCount":4}
  })",200,ok,google);
  assert(!ok.error && !ok.limited && !std::strcmp(ok.answer,"Hello world\n?"));
  assert(ok.accounted && ok.tokens.input==120 && ok.tokens.output==16 && ok.tokens.cached==42);
  Reply shortReply;
  parse(R"({"candidates":[{"finishReason":"MAX_TOKENS","content":{"role":"model","parts":[{"text":"partial"}]}}]})",
        200,shortReply,google);
  assert(!shortReply.error && shortReply.limited && !std::strcmp(shortReply.answer,"partial"));
  for (auto data : {"invalid", "{}", R"({"promptFeedback":{"blockReason":"SAFETY"}})",
      R"({"candidates":[{"finishReason":"SAFETY","content":{"role":"model","parts":[{"text":"unsafe"}]}}]})",
      R"({"candidates":[{"finishReason":"STOP","content":{"role":"model","parts":[{"thought":true,"text":"hidden"}]}}]})"}) {
    Reply failed;
    parse(data,200,failed,google);
    assert(failed.error && !*failed.answer);
  }
  for (int status : {400,401,403,404,429,503}) {
    Reply failed;
    parse(R"({"error":{"message":"sensitive"}})",status,failed,google);
    assert(failed.error && !*failed.answer && !std::strstr(failed.error,"sensitive"));
    if (status==429) assert(std::strstr(failed.error,"quota"));
  }
}

int main() {
  gemini();
  online::Reply ok;
  online::parse(R"({
    "status":"completed",
    "output":[{"type":"reasoning"},{"type":"message","role":"assistant","content":[
      {"type":"output_text","text":"One\nTwo"},{"type":"output_text","text":"Three"}]}],
    "usage":{"input_tokens":145,"input_tokens_details":{"cached_tokens":60},"output_tokens":23}
  })", 200, ok);
  assert(!ok.error && !std::strcmp(ok.answer, "One\nTwo\nThree"));
  assert(ok.accounted && ok.tokens.input==145 && ok.tokens.output==23 && ok.tokens.cached==60);
  online::Reply quota;
  online::parse(R"({"error":{"code":"credit_balance_exhausted"}})",429,quota);
  assert(quota.error && std::strstr(quota.error,"credit") && !quota.accounted);
  online::Reply rate;
  online::parse(R"({"error":{"code":"rate_limit_exceeded"}})",429,rate);
  assert(rate.error && std::strstr(rate.error,"Rate"));
  online::Reply invalid;
  online::parse("not JSON",200,invalid);
  assert(invalid.error && !invalid.accounted && !*invalid.answer);
  online::Reply key;
  online::parse("{}",401,key);
  assert(key.error && !*key.answer);
  online::Reply partial;
  const auto large=std::string(R"({"status":"incomplete","output":[{"type":"message","role":"assistant","content":[{"type":"output_text","text":")")+
      std::string(2000, 'Z')+R"("}]}]})";
  online::parse(large.c_str(),200,partial);
  assert(!partial.error && partial.limited && std::strlen(partial.answer)==online::maxAnswer);
}
