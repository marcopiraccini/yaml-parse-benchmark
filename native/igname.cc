// igname (github.com/jasnell/igname) reports parse events; the handler builds
// the V8 values directly from them, with no intermediate tree. Mappings are
// created with one Object::New per mapping (all names and values at once),
// scalars are resolved with igname's core schema resolver.
// Benchmark binding: scalar keys only, no aliases.
#include <node.h>
#include <v8.h>
#include <string>
#include <vector>
#include <igname/igname.hpp>

using namespace v8;

// Never destroyed: a static Global would be reset at exit, after the isolate
// is gone.
static Global<Value>* g_object_prototype = nullptr;

struct Builder : igname::BaseHandler {
  struct Frame {
    bool mapping;
    bool expect_key;
    size_t names_start;
    size_t values_start;
  };
  Isolate* iso;
  std::vector<Frame> stack;
  std::vector<Local<Name>> names;
  std::vector<Local<Value>> values;

  explicit Builder(Isolate* isolate) : iso(isolate) {}

  bool IsKey() const { return !stack.empty() && stack.back().mapping && stack.back().expect_key; }
  void Push(Local<Value> value) {
    values.push_back(value);
    if (!stack.empty() && stack.back().mapping) stack.back().expect_key = true;
  }

  bool OnSequenceStart(igname::CollectionStyle, const igname::NodeInfo&) {
    if (IsKey()) return false;
    stack.push_back({false, false, names.size(), values.size()});
    return true;
  }
  bool OnMappingStart(igname::CollectionStyle, const igname::NodeInfo&) {
    if (IsKey()) return false;
    stack.push_back({true, true, names.size(), values.size()});
    return true;
  }
  bool OnSequenceEnd() {
    Frame f = stack.back();
    stack.pop_back();
    Local<Value> array = Array::New(iso, values.data() + f.values_start, values.size() - f.values_start);
    values.resize(f.values_start);
    Push(array);
    return true;
  }
  bool OnMappingEnd() {
    Frame f = stack.back();
    stack.pop_back();
    Local<Value> object = Object::New(iso, g_object_prototype->Get(iso),
                                      names.data() + f.names_start,
                                      values.data() + f.values_start,
                                      values.size() - f.values_start);
    names.resize(f.names_start);
    values.resize(f.values_start);
    Push(object);
    return true;
  }
  bool OnScalar(std::string_view value, igname::ScalarStyle style, const igname::NodeInfo& info) {
    if (IsKey()) {
      names.push_back(String::NewFromUtf8(iso, value.data(), NewStringType::kInternalized,
                                          static_cast<int>(value.size())).ToLocalChecked());
      stack.back().expect_key = false;
      return true;
    }
    igname::ScalarValue v;
    if (igname::ResolveScalar(value, style, info.tag, &v) == igname::ResolveStatus::kInvalid) return false;
    switch (v.kind) {
      case igname::ScalarKind::kNull: Push(Null(iso)); break;
      case igname::ScalarKind::kBool: Push(Boolean::New(iso, v.boolean)); break;
      case igname::ScalarKind::kInt:
        Push(Number::New(iso, v.overflow ? v.number : static_cast<double>(v.integer)));
        break;
      case igname::ScalarKind::kFloat: Push(Number::New(iso, v.number)); break;
      case igname::ScalarKind::kString:
        Push(String::NewFromUtf8(iso, value.data(), NewStringType::kNormal,
                                 static_cast<int>(value.size())).ToLocalChecked());
        break;
    }
    return true;
  }
  bool OnAlias(std::string_view, const igname::Mark&) { return false; }
};

struct Counter : igname::BaseHandler {
  size_t count = 0;
  bool OnScalar(std::string_view, igname::ScalarStyle, const igname::NodeInfo&) { count++; return true; }
};

static void Parse(const FunctionCallbackInfo<Value>& args) {
  Isolate* iso = args.GetIsolate();
  String::Utf8Value text(iso, args[0]);
  Builder builder(iso);
  igname::Result result = igname::Parse(std::string_view(*text, text.length()), builder);
  if (!result) {
    iso->ThrowException(Exception::SyntaxError(String::NewFromUtf8(iso, result.message).ToLocalChecked()));
    return;
  }
  if (builder.values.empty()) {
    args.GetReturnValue().SetNull();
  } else if (builder.values.size() == 1) {
    args.GetReturnValue().Set(builder.values[0]);
  } else {
    args.GetReturnValue().Set(Array::New(iso, builder.values.data(), builder.values.size()));
  }
}

static void ParseOnly(const FunctionCallbackInfo<Value>& args) {
  Isolate* iso = args.GetIsolate();
  String::Utf8Value text(iso, args[0]);
  Counter counter;
  igname::Parse(std::string_view(*text, text.length()), counter);
  args.GetReturnValue().Set(Integer::New(iso, static_cast<int32_t>(counter.count)));
}

static void Init(Local<Object> exports, Local<Value>, void*) {
  Isolate* iso = Isolate::GetCurrent();
  g_object_prototype = new Global<Value>(iso, Object::New(iso)->GetPrototype());
  NODE_SET_METHOD(exports, "parse", Parse);
  NODE_SET_METHOD(exports, "parseOnly", ParseOnly);
}
NODE_MODULE(NODE_GYP_MODULE_NAME, Init)
