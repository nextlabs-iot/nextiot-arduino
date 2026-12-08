// NextIoT's own JSON: what the device reads from NextIoT and what it writes.
#include "NextIoTJson.h"

#include <cassert>
#include <iostream>
#include <string>

static bool parses(const char* text) { return NextIoTJson::parse(text, std::strlen(text)).ok(); }

int main() {
  // Valid and invalid documents.
  for (const char* good : {"{}", "[]", " {\"a\":1} ", "\"x\"", "0", "-0.5e+3", "true", "null",
                           "[1,[2,[3]],{\"k\":\"v\\u00e9\\n\"}]", "{\"a\":{\"b\":[true,false,null]}}"}) {
    assert(parses(good));
  }
  for (const char* bad : {"", " ", "{", "}", "{\"a\"}", "{\"a\":}", "{a:1}", "[1,]", "[,1]", "{\"a\":1,}",
                          "01", "1.", ".5", "-", "1e", "tru", "nul", "\"abc", "\"a\\x\"", "\"\\u12\"",
                          "{\"a\":1}x", "[1] [2]", "\"tab\there\"", "{\"a\" 1}"}) {
    assert(!parses(bad));
  }
  std::string deep;
  for (int i = 0; i < 30; ++i) deep += "[";
  for (int i = 0; i < 30; ++i) deep += "]";
  assert(!parses(deep.c_str()));  // deeper than 24 levels

  // Looking things up.
  const String text = "{\"id\":\"c-1\",\"name\":\"set_led\",\"value\":{\"on\":true,\"level\":42.5},"
                      "\"expires_at\":1765000000,\"list\":[1,\"two\",{\"three\":3}],"
                      "\"esc\":\"a\\\"b\\\\c\\/d\\u00e9\\ud83d\\ude00\",\"neg\":-12,\"big\":4294967296,\"frac\":1.5,"
                      "\"k\\u0065y\":\"escaped key\"}";
  const NextIoTJson doc = NextIoTJson::parse(text);
  assert(doc.isObject() && doc.size() == 10);
  assert(doc["id"].str() == "c-1" && doc["id"].equals("c-1") && !doc["id"].equals("c-2"));
  assert(doc["missing"].type() == NextIoTJson::Missing && doc["missing"].str("dflt") == "dflt");
  assert(doc["value"]["on"].boolean() && doc["value"]["level"].number() == 42.5);
  assert(doc["value"].text() == "{\"on\":true,\"level\":42.5}");
  assert(doc["expires_at"].uint() == 1765000000u && doc["expires_at"].number() == 1765000000.0);
  assert(doc["list"].size() == 3 && doc["list"].at(1).str() == "two" && doc["list"].at(2)["three"].integer() == 3);
  assert(doc["list"].at(3).type() == NextIoTJson::Missing);
  assert(doc["esc"].str() == "a\"b\\c/d\xc3\xa9\xf0\x9f\x98\x80");
  assert(doc["key"].str() == "escaped key");
  assert(doc["neg"].integer() == -12 && doc["neg"].uint(7) == 7);   // no negative uint
  assert(doc["big"].uint(9) == 9 && doc["frac"].uint(9) == 9 && doc["frac"].integer(9) == 9);
  assert(doc["id"].number(3) == 3 && doc["id"].boolean(true));        // wrong types: fallbacks
  assert(doc["name"].text() == "set_led" && NextIoTJson().text() == "");
  // A string as a number, a number as a string: fallbacks, never a guess.
  assert(NextIoTJson::parse(String("{\"n\":\"5\"}"))["n"].uint(1) == 1);
  assert(NextIoTJson::parse(String("{\"s\":5}"))["s"].str("none") == "none");

  // Walking members.
  NextIoTJson::Cursor cursor;
  NextIoTJson key, value;
  int members = 0;
  while (doc["value"].nextMember(cursor, key, value)) ++members;
  assert(members == 2);
  NextIoTJson::Cursor items;
  NextIoTJson item;
  int count = 0;
  while (NextIoTJson::parse(String("[ ]")).nextItem(items, item)) ++count;
  assert(count == 0);

  // Writing.
  String out;
  NextIoTJsonWriter json(out);
  json.beginObject()
      .field("text", "q\"uo\\te\n\x01")
      .field("flag", true)
      .field("int", -42)
      .field("uint", 4000000000UL)
      .field("small", static_cast<uint8_t>(200))
      .field("float", 23.5f)
      .field("tenth", 0.1f)
      .field("double", 0.1)
      .field("third", 1.0 / 3.0)
      .field("min", -9223372036854775807LL - 1)
      .key("nan").value(NAN)
      .key("list").beginArray().value(1).value("two").beginObject().endObject().beginArray().endArray().endArray()
      .key("raw").raw(String("{\"x\":[1]}"))
      .key("null").null()
      .endObject();
  if (std::getenv("SHOW")) std::cout << out << std::endl;
  assert(out == "{\"text\":\"q\\\"uo\\\\te\\n\\u0001\",\"flag\":true,\"int\":-42,\"uint\":4000000000,"
                "\"small\":200,\"float\":23.5,\"tenth\":0.1,\"double\":0.1,\"third\":0.3333333333333333,"
                "\"min\":-9223372036854775808,\"nan\":null,\"list\":[1,\"two\",{},[]],\"raw\":{\"x\":[1]},\"null\":null}");
  // What is written reads back the same.
  const NextIoTJson back = NextIoTJson::parse(out);
  assert(back.ok() && back["text"].str() == "q\"uo\\te\n\x01" && back["list"].size() == 4);
  assert(back["third"].number() == 1.0 / 3.0);
  assert(nextiotJsonValue(12.25f) == "12.25" && nextiotJsonValue("x") == "\"x\"" && nextiotJsonValue(false) == "false");
  std::cout << "PASS: JSON reading (validation, escapes, lookups, numbers) and writing (escapes, numbers, nesting)\n";
}
