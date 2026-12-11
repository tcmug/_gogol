// Model-facing reply shaping for MCP tools (PRD 792a417).
//
// Principle: a tool reply answers the question and carries only the information that
// supports it. These are pure transforms over the FULL reply JSON the shared formatters
// build (the CLI keeps printing the full form): they drop identifiers the agent can't
// use, collapse values that repeat on every entry, round floats, omit defaults, and
// (recall) drop hits that the ranking itself marks as irrelevant.
#pragma once

#include "mcp/json.h"

namespace gogol {
namespace mcp {

// Recall relevance thresholds. cosine is comparable across queries; the keyword part
// of the blended score is min-max normalized PER QUERY, so keyword-only hits are kept
// relative to the best keyword-only hit instead of by an absolute floor.
inline constexpr double kRecallMinCosine = 0.55;      // semantic hits: keep >= this
inline constexpr double kRecallKwKeepFraction = 0.5;  // keyword-only: keep >= best * this
inline constexpr int kRecallKwMaxHits = 5;            // keyword-only: at most this many

// Keep relevant recall hits (input: the full `results` array, ranked). Rules:
// semantic hits (have `cosine`) need cosine >= kRecallMinCosine; keyword-only hits (no
// `cosine`) need score >= kRecallKwKeepFraction * best keyword-only score and are
// capped at kRecallKwMaxHits; hits that matched both arms (score above their semantic
// share) are always kept; never returns empty for a non-empty input (keeps the top hit).
Json filter_recall_hits(const Json& results);

// Slim recall reply: {repo?, low_confidence?, indexing?, results:[{id, score, type,
// path?, line?, end_line?, symbol?, snippet}]}. `repo` is stated once when every hit
// shares it, and paths are relative to it; a hit outside it keeps its full path.
// Filters with filter_recall_hits first.
Json slim_recall(const Json& full);

// Slim graph replies: edges lose the per-edge repo SHA and `kind` when the caller
// filtered by kind; delve edges drop the side that is the asked-for symbol.
Json slim_links(const Json& full, const std::string& kind_filter);
Json slim_delve(const Json& full);

// Slim metrics: function rows keep name, file, line, complexity, lines.
Json slim_metrics(const Json& full);

}  // namespace mcp
}  // namespace gogol
