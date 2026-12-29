// tests/unit/io/test_s12_step_robustness.cpp
//
// S12 — THE READER ON ADVERSARIAL INPUTS (ADR-0052, A5): empty, blank,
// truncated, broken-header, undefined-reference, duplicate-id, garbage-
// byte, CRLF-only, kilometric-line files. Every one of them is refused
// BY NAME — a StepError carrying the cause, or a recorded refusal naming
// the entity — and none of them crashes: the TU running to its end is
// the zero-crash evidence (the cases run under the ASan/UBSan preset
// like every other).
//
// The base text is the writer's own box file; every case mutates it, so
// the inputs stay legal Part 21 everywhere but at the one defect under
// test.

#include <doctest/doctest.h>

#include "CAD_0/brep/factory.hpp"
#include "CAD_0/io/step.hpp"

#include <cstring>
#include <string>
#include <vector>

namespace {

namespace b = CAD_0::brep;
namespace io = CAD_0::io;
using io::step::ReadResult;
using io::step::StepError;

std::string box_text() {
    auto box = b::make_box({1.0, 1.0, 1.0});
    return io::step::write_body(*box);
}

std::string cylinder_text() {
    auto cyl = b::make_cylinder(1.25, 3.0);
    return io::step::write_body(*cyl);
}

// Replace the first occurrence of `from` by `to`; the test checks the
// replacement happened (a mutation that silently missed is a test bug).
std::string replace_first(const std::string& text, const std::string& from, const std::string& to) {
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    return text.substr(0, at) + to + text.substr(at + from.size());
}

// The whole-file refusal: StepError, and its message carries the name.
void expect_named_refusal(const std::string& text, const char* needle) {
    try {
        const ReadResult r = io::step::read_body(text);
        // A whole-file defect that came back as a body would be silence.
        FAIL_CHECK("the reader returned a body (", r.faces.size(), " faces, ", r.refusals.size(),
                   " refusals) where a refusal naming '", std::string(needle), "' was due");
    } catch (const StepError& e) {
        CHECK_MESSAGE(std::strstr(e.what(), needle) != nullptr, "the refusal '", std::string(e.what()),
                      "' does not name '", std::string(needle), "'");
    }
}

// The per-entity refusal: the result records it, naming the entity.
void expect_recorded_refusal(const std::string& text, const char* needle) {
    const ReadResult r = io::step::read_body(text);
    CHECK_FALSE(r.complete());
    bool named = false;
    for (const std::string& refusal : r.refusals) named = named || std::strstr(refusal.c_str(), needle) != nullptr;
    CHECK_MESSAGE(named, "no recorded refusal names '", std::string(needle), "' (first: ",
                  r.refusals.empty() ? std::string("-") : r.refusals.front(), ")");
}

std::string cut(const std::string& text, std::size_t keep) { return text.substr(0, std::min(keep, text.size())); }

} // namespace

TEST_CASE("S12 robustness: the empty, the blank and the garbage are refused by name") {
    expect_named_refusal("", "empty");
    expect_named_refusal("   \n\t\r\n", "empty or blank");
    std::string garbage;
    for (int i = 0; i < 4096; ++i) garbage.push_back(static_cast<char>((i * 131 + 7) & 0xFF));
    expect_named_refusal(garbage, "ISO-10303-21");
    std::string nul_bytes = box_text();
    nul_bytes.insert(nul_bytes.find("DATA;") + 5, std::string("\n#999999=FOO(") + std::string("\0\1\2", 3) + ");");
    expect_named_refusal(nul_bytes, "not Part 21");
}

TEST_CASE("S12 robustness: the truncated and the broken-header files are refused by name") {
    const std::string base = box_text();
    // the header cut before ENDSEC
    expect_named_refusal(cut(base, base.find("FILE_SCHEMA") + 10), "unexpected end of input");
    // no FILE_SCHEMA at all
    std::string no_schema = base;
    const std::size_t a = no_schema.find("FILE_SCHEMA(");
    no_schema.erase(a, no_schema.find('\n', a) - a + 1);
    expect_named_refusal(no_schema, "no FILE_SCHEMA");
    // a header without any entity
    expect_named_refusal("ISO-10303-21;\nHEADER;\nENDSEC;\nDATA;\nENDSEC;\nEND-ISO-10303-21;\n", "header section is empty");
    // no DATA section
    expect_named_refusal("ISO-10303-21;\nHEADER;\nFILE_SCHEMA(('CONFIG_CONTROL_DESIGN'));\nENDSEC;\nEND-ISO-10303-21;\n",
                         "DATA");
    // cut inside the DATA section, at a few depths
    for (const double fraction : {0.3, 0.5, 0.7, 0.9, 0.99}) {
        const std::size_t at = static_cast<std::size_t>(static_cast<double>(base.size()) * fraction);
        expect_named_refusal(cut(base, at), "unexpected end of input");
    }
    // the closing keyword missing or mangled
    expect_named_refusal(cut(base, base.find("END-ISO-10303-21")), "unexpected end of input");
    expect_named_refusal(replace_first(base, "END-ISO-10303-21;", "END-ISO-10303-20;"), "END-ISO-10303-21");
    // trailing content after the closing keyword
    expect_named_refusal(base + "\n#1=CARTESIAN_POINT('',(0.,0.,0.));\n", "trailing content");
}

TEST_CASE("S12 robustness: the broken graph is refused by name - undefined reference, duplicate id, no solid, two solids") {
    const std::string base = box_text();
    expect_named_refusal(replace_first(base, "MANIFOLD_SOLID_BREP('body',#", "MANIFOLD_SOLID_BREP('body',#999999"),
                         "undefined entity #999999");
    // a duplicate id: the first entity twice
    const std::size_t first = base.find("#1 = ");
    const std::size_t first_end = base.find('\n', first) + 1;
    const std::string line = base.substr(first, first_end - first);
    expect_named_refusal(base.substr(0, first_end) + line + base.substr(first_end), "defined twice");
    // no solid
    {
        std::string no_solid = base;
        const std::size_t at = no_solid.find("MANIFOLD_SOLID_BREP('body'");
        const std::size_t start = no_solid.rfind("#", at);
        no_solid.erase(start, no_solid.find('\n', at) - start + 1);
        expect_named_refusal(no_solid, "carries no solid");
    }
    // two solids: assemblies are out of the vocabulary
    {
        std::string two = base;
        const std::size_t at = two.find("MANIFOLD_SOLID_BREP('body'");
        const std::size_t start = two.rfind("#", at);
        const std::size_t end = two.find('\n', at) + 1;
        two.insert(end, "#999998 = " + two.substr(two.find("MANIFOLD_SOLID_BREP", start), end - two.find("MANIFOLD_SOLID_BREP", start)));
        expect_named_refusal(two, "assemblies");
    }
    // a shell that is not a shell
    expect_named_refusal(replace_first(base, "CLOSED_SHELL('',(", "POLY_LOOP('',("), "neither a CLOSED_SHELL nor an OPEN_SHELL");
}

TEST_CASE("S12 robustness: the broken tokens are refused by name - stray characters, bad numbers, unterminated strings, deep nesting") {
    const std::string base = box_text();
    // a stray character where a parameter was due
    expect_named_refusal(replace_first(base, "CARTESIAN_POINT('',(", "CARTESIAN_POINT('',@("), "not Part 21");
    // a malformed number
    expect_named_refusal(replace_first(base, "CARTESIAN_POINT('',(", "CARTESIAN_POINT('',(1.e,"), "number");
    // an unterminated string
    // an unterminated string: the file cut right after the opening quote of its
    // last quoted name, so that no closing quote follows
    expect_named_refusal(cut(base, base.rfind("SHAPE_REPRESENTATION('") + std::strlen("SHAPE_REPRESENTATION('")),
                         "inside a string");
    // nesting beyond the bound
    {
        std::string deep = "ISO-10303-21;\nHEADER;\nFILE_SCHEMA(('CONFIG_CONTROL_DESIGN'));\nENDSEC;\nDATA;\n#1=FOO(";
        for (int i = 0; i < 70; ++i) deep += "(";
        deep += ");\nENDSEC;\nEND-ISO-10303-21;\n";
        expect_named_refusal(deep, "nested deeper than 64");
    }
    // a reference without an id, and a zero id
    {
        std::string dollar = base;
        const std::size_t at = dollar.find("MANIFOLD_SOLID_BREP('body',#") + std::strlen("MANIFOLD_SOLID_BREP('body',");
        dollar.replace(at, dollar.find(')', at) - at, "$");
        expect_named_refusal(dollar, "entity reference");
    }
    expect_named_refusal(replace_first(base, "#1 = ", "#0 = "), "positive");
}

TEST_CASE("S12 robustness: the unknown surface and the unknown curve are refused per entity, by name") {
    const std::string base = box_text();
    // the first face's plane becomes a B-spline surface
    expect_recorded_refusal(replace_first(base, "PLANE('',", "B_SPLINE_SURFACE_WITH_KNOTS('',"),
                            "B_SPLINE_SURFACE_WITH_KNOTS");
    // the first line becomes a polyline
    expect_recorded_refusal(replace_first(base, "LINE('',", "POLYLINE('',"), "POLYLINE");
    // a negative cylinder radius: a whole-file refusal
    {
        std::string neg = cylinder_text();
        const std::size_t at = neg.find("CYLINDRICAL_SURFACE('',");
        const std::size_t comma = neg.rfind(',', neg.find(')', at));
        neg.insert(comma + 1, "-");
        expect_named_refusal(neg, "radius is not positive");
    }
}

TEST_CASE("S12 robustness: a CRLF-only file and a kilometric line are digested like the base") {
    const std::string base = box_text();
    const ReadResult reference = io::step::read_body(base);
    REQUIRE(reference.complete());

    // every line ending doubled: the bytes are read, never normalized away
    std::string crlf;
    for (const char c : base)
        if (c == '\n') crlf += "\r\n";
        else crlf += c;
    const ReadResult r = io::step::read_body(crlf);
    CHECK(r.complete());
    CHECK(r.faces.size() == reference.faces.size());
    CHECK(r.edges.size() == reference.edges.size());
    CHECK(r.points.size() == reference.points.size());
    CHECK(r.schema == reference.schema);

    // a one-megabyte comment on a single line, and a one-megabyte string
    std::string long_line = base;
    long_line.insert(long_line.find("DATA;") + 5, "\n/*" + std::string(1000 * 1000, 'x') + "*/");
    const ReadResult r2 = io::step::read_body(long_line);
    CHECK(r2.complete());
    CHECK(r2.faces.size() == reference.faces.size());

    std::string long_name = replace_first(base, "PRODUCT('body','body'", "PRODUCT('" + std::string(1000 * 1000, 'y') + "','body'");
    const ReadResult r3 = io::step::read_body(long_name);
    CHECK(r3.complete());
    CHECK(r3.faces.size() == reference.faces.size());
}
