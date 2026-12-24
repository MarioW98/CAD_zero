// tests/unit/io/test_version_gate.cpp
//
// THE VERSION-SENTENCE GATE (S02, F6 paid — the injunction the two
// audits share, prescribed with the same words twice): "a test that
// reads kNativeVersion and refuses the stale version sentence"
// (2026-11-20 §6 items 2/3; 2026-12-23 S01 §5/F6). From this bite a
// version bump that leaves the vetrina's sentences behind is RED —
// the F1/F2/F4 drift class cannot land in silence again.
//
// THE LAW, minimal and ligneux: every NAMED SEAT must contain the
// string "v" + kNativeVersion's own fields — built HERE, because
// version_to_string is internal to native.cpp (file-scope, not in
// the header: this TU cannot reach it; the one-line duplication is
// declared and deliberate, the same string the writer writes). The
// seats are the four the Fase 0 audit corrected (its §6): the two
// README sentences (the migration chain, the Save phrase), the
// CONTRIBUTING two-axes table's Format cell, the register's
// format bullet. The gate judges ONLY the named seats — the past
// versions spoken LEGITIMATELY elsewhere (the migrator chain's own
// history inside the seat, the ADRs, the native_v0_x_0 goldens,
// the frozen CHANGELOG) are not the gate's business; a chain that
// ends at the current version is FOUND green (its ending IS the
// sentence), a chain that stops short is exactly the F2 drift
// this gate hunts.
//
// NO hardcoded line numbers (they drift — the seats are found by
// their anchor phrases), NO absolute paths (CAD_0_SOURCE_DIR, the
// golden precedent). The failure is ACTIONABLE WITH THE NAME (the
// house's rejection law): which file does not speak the current
// version, which string was expected, and the remedy — update the
// sentence in the same bite that bumps kNativeVersion. Never a
// mute assert.
//
// F5 — the debt this same bite pays beside the gate: the
// consumption suite's case-6 comment said "saved in v0.7.0" while
// the code saves at the CURRENT version and the test is
// version-independent. Paid THERE (one clause, this bite's own
// tests-touching vehicle), said here.

#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>

#include <doctest/doctest.h>

#include "CAD_0/io/native.hpp"

namespace native = CAD_0::io::native;

namespace {

// The version string the writer writes, built from the constant
// the writer itself consumes (kNativeVersion) — version_to_string
// is internal to native.cpp and not reachable from a test TU, so
// this one line is the declared duplication the two audits'
// prescription implies: the gate reads THE CONSTANT, never a
// string copied by hand.
std::string current_version_string() {
    return "v" + std::to_string(native::kNativeVersion.major) + "." +
           std::to_string(native::kNativeVersion.minor) + "." +
           std::to_string(native::kNativeVersion.patch);
}

// The whole file, one read — no line numbers (they drift); the
// seats are found by their anchor phrases. The judgement is the
// anchor's OWN LINE (the seat's sentence lives on one line in
// every named file — the README bullets, the table row, the
// register bullet's first line): a version spoken elsewhere in
// the file can never green the seat, the anchored line itself
// must speak it.
std::optional<std::string> read_seat(const std::string& path_from_root,
                                     const std::string& anchor) {
    const auto path = std::filesystem::path(CAD_0_SOURCE_DIR) / path_from_root;
    std::ifstream in(path);
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream ss;
    ss << in.rdbuf();

    std::string whole = ss.str();
    const std::size_t pos = whole.find(anchor);
    if (pos == std::string::npos) {
        return std::nullopt;
    }
    const std::size_t eol = whole.find('\n', pos);
    return whole.substr(pos, eol == std::string::npos ? std::string::npos
                                                      : eol - pos);
}

}  // namespace

TEST_SUITE("io version gate") {

TEST_CASE("the vetrina's version sentences speak kNativeVersion (ADR-0007; the 2026-11-20 §6 and S01 F6 gate)") {
    const std::string v = current_version_string();

    // The four named seats (the Fase 0 audit's §6 corrections) —
    // the sentence is judged from its anchor phrase onward, the
    // whole file read once, no line numbers. The fields are
    // std::string so the failure messages stream the SEAT'S NAME
    // (a char* would print its address — the actionable-name law
    // demands the string).
    struct Seat {
        std::string file;
        std::string anchor;
        std::string what;
    };
    const Seat seats[] = {
        {"README.md", "explicit migration chain", "the migration-chain sentence"},
        {"README.md", "Save / Save As", "the Save sentence"},
        {"CONTRIBUTING.md", "**Format**", "the two-axes table's Format cell"},
        {"docs/status/README.md", "**The native format**", "the register's format bullet"},
    };

    for (const Seat& seat : seats) {
        const auto found = read_seat(seat.file, seat.anchor);
        // Two real CHECKs per seat — the gate must not pass vacuously:
        // the seat found, the sentence speaking the current version.
        // Failure messages carry the file, the seat's name, the
        // expected string and the remedy (the house's rejection law).
        CHECK_MESSAGE(found.has_value(),
                      "the version-sentence gate cannot find its seat: ",
                      seat.file, " does not contain the anchor phrase '",
                      seat.anchor, "' (", seat.what,
                      ") — the seat moved; the gate's seat list follows "
                      "the sentence, never the line number");
        if (!found) {
            continue;
        }

        CHECK_MESSAGE(found->find(v) != std::string::npos,
                      "the version sentence is stale — update it in the "
                      "same bite that bumps kNativeVersion: ",
                      seat.file, " (", seat.what,
                      ") does not speak the current native version '", v,
                      "' (from kNativeVersion, ",
                      "core/io/include/CAD_0/io/native.hpp)");
    }
}

}  // TEST_SUITE
