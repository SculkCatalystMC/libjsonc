import std;
import sculk.jsonc;

int main() {
    if (!sculk::jsonc::ordered_jsonc::from_any_number("1.25", true)) { return 1; }
#if defined(JSONC_USE_EXPECTED)
    auto result = sculk::jsonc::ordered_jsonc::parse(R"({"module":true})");
    if (!result) { return 1; }
    auto serialized = result->dump();
    return serialized && serialized->find("\"module\"") != std::string::npos ? 0 : 1;
#elif defined(JSONC_NO_EXCEPTION)
    auto result = sculk::jsonc::ordered_jsonc::parse(R"({"module":true})");
    if (!result) { return 1; }
    auto serialized = result->try_dump();
    return serialized && serialized->find("\"module\"") != std::string::npos ? 0 : 1;
#else
    auto document   = sculk::jsonc::ordered_jsonc::parse(R"({"module":true})");
    auto serialized = document.dump();
    return serialized.find("\"module\"") != std::string::npos ? 0 : 1;
#endif
}
