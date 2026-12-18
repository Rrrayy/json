// Benchmark for nlohmann/json issue #6241:
// json_pointer::resolve_plain() copies each key segment into string_t token
// before looking it up. Under C++17 a std::string_view lookup avoids the copy.
//
// Build: g++ -std=c++17 -O2 -I <include> bench.cpp -o bench
#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdio>
#include <string>

using json = nlohmann::json;
using ordered_json = nlohmann::ordered_json;

namespace {

constexpr const char* kLongKey = "aaaaaaaaaaaaaaaaaaaaaaaa_long_key";  // 33 chars > SSO
constexpr const char* kShortKey = "short";

json makeDoc(const char* key, int value = 1) {
    json doc = json::object();
    doc[key] = value;
    return doc;
}

json makeReplacePatch(const char* key, int value) {
    return json::array({{{"op", "replace"}, {"path", std::string("/") + key}, {"value", value}}});
}

// One patch array with `n` replace operations on `n` distinct keys, each `keyLen` chars.
json makeBatchPatch(int n, int keyLen) {
    json patch = json::array();
    for (int i = 0; i < n; ++i) {
        std::string key(static_cast<std::size_t>(keyLen), 'a');
        key += std::to_string(i);
        key += "tail";
        patch.push_back({{"op", "replace"}, {"path", "/" + key}, {"value", i}});
    }
    return patch;
}

json makeBatchDoc(int n, int keyLen) {
    json doc = json::object();
    for (int i = 0; i < n; ++i) {
        std::string key(static_cast<std::size_t>(keyLen), 'a');
        key += std::to_string(i);
        key += "tail";
        doc[key] = i;
    }
    return doc;
}

template<typename T>
double timeIt(int rounds, int inner, const T& doc, const json& patch) {
    // warm-up
    {
        T copy = doc;
        copy.patch_inplace(patch);
        (void)copy;
    }
    double best = 1e30;
    for (int r = 0; r < rounds; ++r) {
        T copy = doc;
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < inner; ++i) {
            copy.patch_inplace(patch);
        }
        const auto stop = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(stop - start).count();
        if (ms < best) best = ms;
    }
    return best;
}

}  // namespace

int main() {
    const int rounds = 9;

    // 1-op replace, long key
    {
        const json patch = makeReplacePatch(kLongKey, 2);
        const json doc = makeDoc(kLongKey);
        const ordered_json odoc = makeDoc(kLongKey);
        const double a = timeIt(rounds, 2000, doc, patch);
        const double b = timeIt(rounds, 2000, odoc, patch);
        std::printf("single json  : %8.4f ms\n", a);
        std::printf("single ordered: %8.4f ms\n", b);
    }

    // 1-op replace, short key (control)
    {
        const json patch = makeReplacePatch(kShortKey, 2);
        const json doc = makeDoc(kShortKey);
        const ordered_json odoc = makeDoc(kShortKey);
        const double a = timeIt(rounds, 2000, doc, patch);
        const double b = timeIt(rounds, 2000, odoc, patch);
        std::printf("control json : %8.4f ms\n", a);
        std::printf("control ord  : %8.4f ms\n", b);
    }

    // batch: 10x 2000-op replace
    {
        const int n = 2000;
        const json patch = makeBatchPatch(n, 24);
        const json doc = makeBatchDoc(n, 24);
        const ordered_json odoc = makeBatchDoc(n, 24);
        const double a = timeIt(rounds, 10, doc, patch);
        const double b = timeIt(rounds, 10, odoc, patch);
        std::printf("batch json   : %8.4f ms\n", a);
        std::printf("batch ordered: %8.4f ms\n", b);
    }

    // correctness check: same result as patch()
    {
        const json doc = makeDoc(kLongKey);
        const json patch = makeReplacePatch(kLongKey, 42);
        json a = doc;
        ordered_json b = doc;
        a.patch_inplace(patch);
        b.patch_inplace(patch);
        std::printf("correct: %s\n", (a == json(b) ? "ok" : "FAIL"));
    }

    return 0;
}
