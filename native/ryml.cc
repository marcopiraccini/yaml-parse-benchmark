// rapidyaml 0.16.0 parses the YAML text in place; the values are built
// through the public V8 API, either with one Object::Set per key or with one
// Object::New per mapping. Plain
// scalars are resolved with the YAML 1.2 core schema.
#include <node.h>
#include <v8.h>
#include <charconv>
#include <cstring>
#include <string>
#include <vector>
#include "rapidyaml.hpp"

using namespace v8;

// Never destroyed: a static Global would be reset at exit, after the isolate
// is gone.
static Global<Value>* g_object_prototype = nullptr;

static bool AllDigits(const char* p, size_t n) {
  if (n == 0) return false;
  for (size_t i = 0; i < n; i++) if (p[i] < '0' || p[i] > '9') return false;
  return true;
}

// Core schema: null, bool, int (decimal, 0x, 0o), float; otherwise string.
static Local<Value> Scalar(Isolate* iso, ryml::csubstr s, bool quoted, bool tagged) {
  if (!quoted && !tagged) {
    size_t n = s.len;
    const char* p = s.str;
    if (n == 0 || s == "~" || s == "null" || s == "Null" || s == "NULL") return Null(iso);
    if (s == "true" || s == "True" || s == "TRUE") return True(iso);
    if (s == "false" || s == "False" || s == "FALSE") return False(iso);
    size_t off = (n > 0 && (p[0] == '-' || p[0] == '+')) ? 1 : 0;
    if (AllDigits(p + off, n - off)) {
      double v = 0;
      std::from_chars(p + off, p + n, v);
      return Number::New(iso, p[0] == '-' ? -v : v);
    }
    if (n > 2 && p[0] == '0' && (p[1] == 'x' || p[1] == 'o')) {
      unsigned long long v = 0;
      auto r = std::from_chars(p + 2, p + n, v, p[1] == 'x' ? 16 : 8);
      if (r.ec == std::errc() && r.ptr == p + n) return Number::New(iso, static_cast<double>(v));
    }
    if (s == ".inf" || s == ".Inf" || s == ".INF" || s == "+.inf") return Number::New(iso, INFINITY);
    if (s == "-.inf" || s == "-.Inf" || s == "-.INF") return Number::New(iso, -INFINITY);
    if (s == ".nan" || s == ".NaN" || s == ".NAN") return Number::New(iso, NAN);
    bool floatish = n > 0;
    bool has_digit = false;
    for (size_t i = off; i < n && floatish; i++) {
      char c = p[i];
      if (c >= '0' && c <= '9') has_digit = true;
      else if (c != '.' && c != 'e' && c != 'E' && c != '-' && c != '+') floatish = false;
    }
    if (floatish && has_digit) {
      double v = 0;
      auto r = std::from_chars(p, p + n, v);
      if (r.ec == std::errc() && r.ptr == p + n) return Number::New(iso, v);
    }
  }
  return String::NewFromUtf8(iso, s.str, NewStringType::kNormal, s.len).ToLocalChecked();
}

template <bool kBatch>
static Local<Value> Build(Isolate* iso, Local<Context> ctx, ryml::ConstNodeRef node) {
  if (node.is_seq()) {
    std::vector<Local<Value>> items;
    items.reserve(node.num_children());
    for (ryml::ConstNodeRef child : node.children()) items.push_back(Build<kBatch>(iso, ctx, child));
    return Array::New(iso, items.data(), items.size());
  }
  if (node.is_map()) {
    if constexpr (kBatch) {
      std::vector<Local<Name>> names;
      std::vector<Local<Value>> values;
      names.reserve(node.num_children());
      values.reserve(node.num_children());
      for (ryml::ConstNodeRef child : node.children()) {
        ryml::csubstr k = child.key();
        names.push_back(String::NewFromUtf8(iso, k.str, NewStringType::kInternalized, k.len).ToLocalChecked());
        values.push_back(Build<kBatch>(iso, ctx, child));
      }
      return Object::New(iso, g_object_prototype->Get(iso), names.data(), values.data(), names.size());
    } else {
      Local<Object> obj = Object::New(iso);
      for (ryml::ConstNodeRef child : node.children()) {
        ryml::csubstr k = child.key();
        Local<String> key = String::NewFromUtf8(iso, k.str, NewStringType::kInternalized, k.len).ToLocalChecked();
        obj->Set(ctx, key, Build<kBatch>(iso, ctx, child)).Check();
      }
      return obj;
    }
  }
  return Scalar(iso, node.val(), node.is_val_quoted(), node.has_val_tag());
}

// Created in Init(): a static Tree would be constructed before rapidyaml's
// own global callbacks and crash on first allocation.
static ryml::Tree* g_tree = nullptr;

static bool ParseInto(Isolate* iso, Local<Value> input, std::string& buffer) {
  String::Utf8Value text(iso, input);
  buffer.assign(*text, text.length());
  g_tree->clear();
  g_tree->clear_arena();
  ryml::parse_in_place(ryml::to_substr(buffer), g_tree);
  return true;
}

template <bool kBatch>
static void Parse(const FunctionCallbackInfo<Value>& args) {
  Isolate* iso = args.GetIsolate();
  Local<Context> ctx = iso->GetCurrentContext();
  std::string buffer;
  ParseInto(iso, args[0], buffer);
  ryml::ConstNodeRef root = g_tree->crootref();
  if (root.is_stream()) root = root.first_child();
  if (root.is_doc() && root.has_children() && !root.is_map() && !root.is_seq()) root = root.first_child();
  args.GetReturnValue().Set(Build<kBatch>(iso, ctx, root));
}

static void ParseOnly(const FunctionCallbackInfo<Value>& args) {
  Isolate* iso = args.GetIsolate();
  std::string buffer;
  ParseInto(iso, args[0], buffer);
  args.GetReturnValue().Set(Integer::New(iso, static_cast<int32_t>(g_tree->size())));
}

static void Init(Local<Object> exports, Local<Value>, void*) {
  Isolate* iso = Isolate::GetCurrent();
  g_object_prototype = new Global<Value>(iso, Object::New(iso)->GetPrototype());
  g_tree = new ryml::Tree();
  NODE_SET_METHOD(exports, "parseSet", Parse<false>);
  NODE_SET_METHOD(exports, "parseBatch", Parse<true>);
  NODE_SET_METHOD(exports, "parseOnly", ParseOnly);
}
NODE_MODULE(NODE_GYP_MODULE_NAME, Init)
