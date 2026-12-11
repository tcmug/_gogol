#include "mcp/mcp_slim.h"

#include <algorithm>
#include <cmath>

namespace gogol {
namespace mcp {

namespace {

double round2(double v) { return std::round(v * 100.0) / 100.0; }

// The blended score of a hit that matched BOTH arms exceeds its semantic share
// (W_SEM * cosine, W_SEM = 0.6 in Store::query_hybrid) by its keyword contribution.
constexpr double kWSem = 0.6;
bool matched_both(const Json& h) {
    if (!h.contains("cosine")) return false;
    return h.value("score", 0.0) - kWSem * h.value("cosine", 0.0) > 0.005;
}

// Keep a string field only when present and non-empty.
void copy_nonempty(const Json& from, Json& to, const char* key, const char* as = nullptr) {
    auto it = from.find(key);
    if (it == from.end()) return;
    if (it->is_string() && it->get<std::string>().empty()) return;
    to[as ? as : key] = *it;
}

}  // namespace

Json filter_recall_hits(const Json& results) {
    if (!results.is_array() || results.empty()) return results;
    double best_kw = 0.0;
    for (const auto& h : results)
        if (!h.contains("cosine")) best_kw = std::max(best_kw, h.value("score", 0.0));
    Json kept = Json::array();
    int kw_kept = 0;
    for (const auto& h : results) {
        const double score = h.value("score", 0.0);
        bool keep;
        if (matched_both(h)) {
            keep = true;
        } else if (h.contains("cosine")) {
            keep = h.value("cosine", 0.0) >= kRecallMinCosine;
        } else {
            keep = kw_kept < kRecallKwMaxHits && best_kw > 0.0 &&
                   score >= best_kw * kRecallKwKeepFraction;
            if (keep) ++kw_kept;
        }
        if (keep) kept.push_back(h);
    }
    if (kept.empty()) kept.push_back(results[0]);  // never empty: the top-ranked hit
    return kept;
}

Json slim_recall(const Json& full) {
    Json out = Json::object();
    const Json results = filter_recall_hits(full.value("results", Json::array()));

    // State the repo once when every hit that has one shares it.
    std::string repo;
    bool shared = true;
    for (const auto& h : results) {
        const std::string idx = h.value("index", std::string());
        if (idx.empty()) continue;
        if (repo.empty()) repo = idx;
        else if (idx != repo) shared = false;
    }
    if (!shared) repo.clear();
    if (!repo.empty()) out["repo"] = repo;

    Json hits = Json::array();
    for (const auto& h : results) {
        Json s = Json::object();
        copy_nonempty(h, s, "id");
        s["score"] = round2(h.value("score", 0.0));
        copy_nonempty(h, s, "type");
        std::string src = h.value("source", std::string());
        if (!repo.empty() && src.size() > repo.size() && src.compare(0, repo.size(), repo) == 0 &&
            src[repo.size()] == '/')
            src = src.substr(repo.size() + 1);
        if (!src.empty()) s["path"] = src;
        if (h.contains("line")) s["line"] = h["line"];
        if (h.contains("end_line")) s["end_line"] = h["end_line"];
        const std::string sym = h.value("symbol", std::string());
        if (!sym.empty()) s["symbol"] = sym;
        std::string snip = h.value("snippet", std::string());
        // Code chunks repeat the symbol name as the first words of the snippet.
        if (!sym.empty() && snip.compare(0, sym.size() + 2, sym + ". ") == 0)
            snip = snip.substr(sym.size() + 2);
        s["snippet"] = snip;
        if (h.value("via_edge", false)) s["via_edge"] = true;  // only the non-default
        hits.push_back(std::move(s));
    }
    if (full.value("low_confidence", false)) out["low_confidence"] = true;
    if (full.value("indexing", false)) out["indexing"] = true;
    out["results"] = std::move(hits);
    return out;
}

Json slim_links(const Json& full, const std::string& kind_filter) {
    Json out = Json::object();
    Json edges = Json::array();
    for (const auto& e : full.value("links", Json::array())) {
        Json s = Json::object();
        if (kind_filter.empty()) copy_nonempty(e, s, "kind");
        copy_nonempty(e, s, "from");
        copy_nonempty(e, s, "to");
        edges.push_back(std::move(s));
    }
    out["links"] = std::move(edges);
    return out;
}

Json slim_delve(const Json& full) {
    Json out = Json::object();
    Json defs = Json::array();
    for (const auto& d : full.value("definitions", Json::array())) {
        Json s = Json::object();
        copy_nonempty(d, s, "id");
        copy_nonempty(d, s, "source", "path");
        if (d.contains("line")) s["line"] = d["line"];
        if (d.contains("end_line")) s["end_line"] = d["end_line"];
        copy_nonempty(d, s, "content");
        defs.push_back(std::move(s));
    }
    out["definitions"] = std::move(defs);
    // Callers: the asked-for symbol is always `to`, so list who calls it; callees: it is
    // always `from`, so list what it calls. Imports keep both ends (they are file edges).
    auto names = [](const Json& edges, const char* side) {
        Json arr = Json::array();
        for (const auto& e : edges) {
            const std::string n = e.value(side, std::string());
            if (!n.empty() && std::find(arr.begin(), arr.end(), Json(n)) == arr.end())
                arr.push_back(n);
        }
        return arr;
    };
    out["callers"] = names(full.value("callers", Json::array()), "from");
    out["callees"] = names(full.value("callees", Json::array()), "to");
    Json imports = Json::array();
    for (const auto& e : full.value("imports", Json::array())) {
        Json s = Json::object();
        copy_nonempty(e, s, "from");
        copy_nonempty(e, s, "to");
        imports.push_back(std::move(s));
    }
    if (!imports.empty()) out["imports"] = std::move(imports);
    return out;
}

Json slim_metrics(const Json& full) {
    Json out = Json::object();
    Json rows = Json::array();
    for (const auto& f : full.value("functions", Json::array())) {
        Json s = Json::object();
        copy_nonempty(f, s, "name");
        copy_nonempty(f, s, "file");
        if (f.contains("line")) s["line"] = f["line"];
        if (f.contains("complexity")) s["complexity"] = f["complexity"];
        if (f.contains("lines")) s["lines"] = f["lines"];
        rows.push_back(std::move(s));
    }
    out["functions"] = std::move(rows);
    return out;
}

}  // namespace mcp
}  // namespace gogol
