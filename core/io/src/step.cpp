// core/io/src/step.cpp
//
// STEP Part 21 — the AP203 writer and reader (ADR-0052). The grammar is
// parsed here, by hand: a tokenizer over the exchange structure (the
// header and data sections, simple and complex entities, typed values,
// strings with doubled quotes, comments, CRLF and LF), the units chain,
// the geometry graph (solid → shell → faces → bounds → loops → oriented
// edges → edge curves → vertices), and the canonical writer. See the
// header for the vocabulary and the refusal discipline.

#include "CAD_0/io/step.hpp"

#include "CAD_0/brep/analytic.hpp"
#include "CAD_0/brep/bspline.hpp"
#include "CAD_0/brep/pcurve.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace CAD_0::io::step {

namespace {

constexpr double kTwoPi = 6.28318530717958647692;
constexpr int kMaxNesting = 64;
constexpr std::size_t kMaxEntities = 5'000'000;
constexpr double kPlacementCos = 1.0 - 1e-9;  // the axis-placement band (S11's own)
constexpr double kExactBand = 1e-9;           // mm — the writer's own checks

[[noreturn]] void refuse(const std::string& what) { throw StepError("step: " + what); }

std::string id_text(int id) { return "#" + std::to_string(id); }

// The writer's one number format: the shortest form that reads back to
// the same double, locale-free (ADR-0014), always a Part 21 real
// literal (a decimal point, an upper-case signed exponent).
std::string fixed(double v) {
    if (!std::isfinite(v)) refuse("write: a non-finite number cannot be written");
    char buf[64];
    const auto r = std::to_chars(buf, buf + sizeof(buf), v);
    std::string s(buf, r.ptr);
    if (s.find('.') == std::string::npos) {
        const auto e = s.find('e');
        if (e == std::string::npos) s += ".0";
        else s = s.substr(0, e) + ".0" + s.substr(e);
    }
    for (char& c : s)
        if (c == 'e') c = 'E';
    return s;
}

// ---------------------------------------------------------------------------
// The value model and the tokenizer
// ---------------------------------------------------------------------------

struct Value {
    enum class Type { Number, String, Enum, Ref, Null, Star, Binary, List, Typed };
    Type type{Type::Null};
    double number{0.0};
    std::string text;          // String / Enum / Typed (the type name) / Binary
    int ref{-1};               // Ref
    std::vector<Value> items;  // List / Typed (one item)
};

struct Part {
    std::string name;
    std::vector<Value> params;
};

struct Entity {
    int id{0};
    std::vector<Part> parts;   // one for a simple entity, more for a complex one
};

struct Document {
    std::vector<Part> header;
    std::vector<Entity> entities;
};

class Parser {
public:
    explicit Parser(std::string_view text) : t_(text) {}

    Document parse() {
        Document doc;
        skip();
        if (pos_ >= t_.size()) refuse("the file does not start with ISO-10303-21 (it is empty or blank)");
        expect_keyword("ISO-10303-21");
        expect(';');
        skip();
        expect_keyword("HEADER");
        expect(';');
        for (;;) {
            skip();
            if (peek_keyword("ENDSEC")) {
                consume_keyword("ENDSEC");
                expect(';');
                break;
            }
            if (pos_ >= t_.size()) unexpected("inside the HEADER section");
            doc.header.push_back(parse_named_part());
        }
        if (doc.header.empty()) refuse("the header section is empty");
        skip();
        expect_keyword("DATA");
        expect(';');
        for (;;) {
            skip();
            if (peek_keyword("ENDSEC")) {
                consume_keyword("ENDSEC");
                expect(';');
                break;
            }
            if (pos_ >= t_.size()) unexpected("inside the DATA section");
            doc.entities.push_back(parse_data_entity());
            if (doc.entities.size() > kMaxEntities) refuse("more than 5000000 entities");
        }
        skip();
        expect_keyword("END-ISO-10303-21");
        expect(';');
        skip();
        if (pos_ != t_.size()) refuse("trailing content after END-ISO-10303-21 at line " + line_text());
        return doc;
    }

private:
    std::string_view t_;
    std::size_t pos_{0};
    int line_{1};

    std::string line_text() const { return std::to_string(line_); }

    [[noreturn]] void unexpected(const std::string& where) {
        refuse("unexpected end of input at line " + line_text() + " (" + where + ")");
    }

    char peek() const { return pos_ >= t_.size() ? '\0' : t_[pos_]; }

    char advance() {
        const char c = t_[pos_++];
        if (c == '\n') ++line_;
        return c;
    }

    static bool is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
    static bool is_digit(char c) { return c >= '0' && c <= '9'; }
    static bool is_ident(char c) {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || is_digit(c) || c == '_' || c == '!';
    }

    void skip() {
        for (;;) {
            while (pos_ < t_.size() && is_space(t_[pos_])) advance();
            if (pos_ + 1 < t_.size() && t_[pos_] == '/' && t_[pos_ + 1] == '*') {
                advance();
                advance();
                while (pos_ + 1 < t_.size() && !(t_[pos_] == '*' && t_[pos_ + 1] == '/')) advance();
                if (pos_ + 1 >= t_.size()) unexpected("inside a comment");
                advance();
                advance();
                continue;
            }
            return;
        }
    }

    void expect(char c) {
        if (pos_ >= t_.size()) unexpected(std::string("expected '") + c + "'");
        if (t_[pos_] != c)
            refuse("line " + line_text() + ": expected '" + std::string(1, c) + "' and found '" +
                   std::string(1, t_[pos_]) + "'");
        advance();
    }

    bool peek_keyword(std::string_view kw) const { return t_.compare(pos_, kw.size(), kw) == 0; }

    void consume_keyword(std::string_view kw) {
        for (std::size_t i = 0; i < kw.size(); ++i) advance();
    }

    void expect_keyword(std::string_view kw) {
        if (!peek_keyword(kw)) {
            if (pos_ >= t_.size()) unexpected(std::string("expected ") + std::string(kw));
            refuse("line " + line_text() + ": expected " + std::string(kw) + " and found '" +
                   std::string(1, t_[pos_]) + "'");
        }
        consume_keyword(kw);
    }

    std::string read_ident() {
        std::string s;
        while (pos_ < t_.size() && is_ident(t_[pos_])) s += advance();
        if (s.empty()) {
            if (pos_ >= t_.size()) unexpected("an identifier was expected");
            refuse("line " + line_text() + ": an identifier was expected and found '" + std::string(1, t_[pos_]) +
                   "'");
        }
        return s;
    }

    std::string read_string() {
        expect('\'');
        std::string s;
        for (;;) {
            if (pos_ >= t_.size()) unexpected("inside a string");
            const char c = advance();
            if (c == '\'') {
                if (pos_ < t_.size() && t_[pos_] == '\'') {
                    s += '\'';
                    advance();
                    continue;
                }
                return s;
            }
            s += c;
        }
    }

    double read_number() {
        std::string normalized;
        if (peek() == '-' || peek() == '+') normalized += advance();
        bool digits = false;
        while (is_digit(peek())) {
            normalized += advance();
            digits = true;
        }
        if (peek() == '.') {
            advance();
            normalized += ".";
            std::string frac;
            while (is_digit(peek())) {
                frac += advance();
                digits = true;
            }
            normalized += frac.empty() ? "0" : frac;
        }
        if (!digits) refuse("line " + line_text() + ": a number was expected");
        if (peek() == 'e' || peek() == 'E') {
            normalized += 'e';
            advance();
            if (peek() == '-' || peek() == '+') normalized += advance();
            std::string exp_digits;
            while (is_digit(peek())) exp_digits += advance();
            if (exp_digits.empty()) refuse("line " + line_text() + ": a number's exponent has no digits");
            normalized += exp_digits;
        }
        double value = 0.0;
        const auto* first = normalized.data();
        const auto* last = first + normalized.size();
        const auto r = std::from_chars(first, last, value);
        if (r.ec != std::errc() || r.ptr != last)
            refuse("line " + line_text() + ": '" + normalized + "' is not a number");
        if (!std::isfinite(value)) refuse("line " + line_text() + ": '" + normalized + "' is not finite");
        return value;
    }

    Value parse_value(int depth) {
        if (depth > kMaxNesting) refuse("line " + line_text() + ": a list nested deeper than 64");
        skip();
        if (pos_ >= t_.size()) unexpected("inside a parameter list");
        const char c = peek();
        Value v;
        if (c == '(') {
            advance();
            v.type = Value::Type::List;
            skip();
            if (peek() == ')') {
                advance();
                return v;
            }
            for (;;) {
                v.items.push_back(parse_value(depth + 1));
                skip();
                if (peek() == ',') {
                    advance();
                    continue;
                }
                expect(')');
                return v;
            }
        }
        if (c == '\'') {
            v.type = Value::Type::String;
            v.text = read_string();
            return v;
        }
        if (c == '.') {
            advance();
            v.type = Value::Type::Enum;
            v.text = read_ident();
            expect('.');
            return v;
        }
        if (c == '#') {
            advance();
            std::string digits;
            while (is_digit(peek())) digits += advance();
            if (digits.empty()) refuse("line " + line_text() + ": '#' without an entity id");
            if (digits.size() > 10) refuse("line " + line_text() + ": entity id #" + digits + " is out of range");
            v.type = Value::Type::Ref;
            v.ref = std::atoi(digits.c_str());
            if (v.ref <= 0) refuse("line " + line_text() + ": entity ids are positive, got #" + digits);
            return v;
        }
        if (c == '$') {
            advance();
            v.type = Value::Type::Null;
            return v;
        }
        if (c == '*') {
            advance();
            v.type = Value::Type::Star;
            return v;
        }
        if (c == '"') {
            advance();
            v.type = Value::Type::Binary;
            while (pos_ < t_.size() && t_[pos_] != '"') v.text += advance();
            if (pos_ >= t_.size()) unexpected("inside a binary value");
            advance();
            return v;
        }
        if (is_digit(c) || c == '-' || c == '+' || c == '.') {
            v.type = Value::Type::Number;
            v.number = read_number();
            return v;
        }
        if (is_ident(c)) {
            // A typed value: NAME(value), e.g. LENGTH_MEASURE(1.E-07).
            v.type = Value::Type::Typed;
            v.text = read_ident();
            skip();
            expect('(');
            v.items.push_back(parse_value(depth + 1));
            skip();
            expect(')');
            return v;
        }
        std::ostringstream os;
        os << "line " << line_text() << ": character 0x" << std::hex << std::setw(2) << std::setfill('0')
           << static_cast<int>(static_cast<unsigned char>(c)) << " is not Part 21";
        refuse(os.str());
    }

    Part parse_part() {
        Part p;
        p.name = read_ident();
        skip();
        expect('(');
        skip();
        if (peek() == ')') {
            advance();
            return p;
        }
        for (;;) {
            p.params.push_back(parse_value(1));
            skip();
            if (peek() == ',') {
                advance();
                continue;
            }
            expect(')');
            return p;
        }
    }

    Part parse_named_part() {
        Part p = parse_part();
        skip();
        expect(';');
        return p;
    }

    Entity parse_data_entity() {
        Entity e;
        expect('#');
        std::string digits;
        while (is_digit(peek())) digits += advance();
        if (digits.empty()) {
            if (pos_ >= t_.size()) unexpected("an entity id was expected after '#'");
            refuse("line " + line_text() + ": an entity id was expected after '#'");
        }
        if (digits.size() > 10) refuse("line " + line_text() + ": entity id #" + digits + " is out of range");
        e.id = std::atoi(digits.c_str());
        if (e.id <= 0) refuse("line " + line_text() + ": entity ids are positive, got #" + digits);
        skip();
        expect('=');
        skip();
        if (peek() == '(') {
            // A complex entity: (NAME(..)NAME(..)NAME(..)) — the parts follow
            // one another inside the single pair of parentheses.
            advance();
            skip();
            for (;;) {
                if (peek() == ')') {
                    advance();
                    break;
                }
                e.parts.push_back(parse_part());
                skip();
            }
            if (e.parts.size() < 2) refuse("line " + line_text() + ": a complex entity needs two parts");
        } else {
            e.parts.push_back(parse_part());
        }
        skip();
        expect(';');
        return e;
    }
};

// ---------------------------------------------------------------------------
// Accessors over the parsed document
// ---------------------------------------------------------------------------

class Graph {
public:
    explicit Graph(const Document& doc) : doc_(doc) {
        for (const Entity& e : doc.entities)
            if (!by_id_.emplace(e.id, &e).second) refuse("entity " + id_text(e.id) + " is defined twice");
    }

    const Entity& entity(int id) const {
        const auto it = by_id_.find(id);
        if (it == by_id_.end()) refuse("reference to undefined entity " + id_text(id));
        touched_.insert(it->first);
        return *it->second;
    }

    void touch(int id) const { touched_.insert(id); }

    std::size_t touched() const { return touched_.size(); }

    const std::vector<Entity>& all() const { return doc_.entities; }

    std::size_t total() const { return doc_.entities.size(); }

    static const Part* part(const Entity& e, std::string_view name) {
        for (const Part& p : e.parts)
            if (p.name == name) return &p;
        return nullptr;
    }

    // The first part whose name ends with `suffix` (the SHAPE_REPRESENTATION family).
    static const Part* part_suffix(const Entity& e, std::string_view suffix) {
        for (const Part& p : e.parts)
            if (p.name.size() >= suffix.size() &&
                p.name.compare(p.name.size() - suffix.size(), suffix.size(), suffix) == 0)
                return &p;
        return nullptr;
    }

    // The geometric part of an entity — its type name and parameters.
    static const Part* geometric(const Entity& e) {
        if (e.parts.size() == 1) return &e.parts[0];
        for (const Part& p : e.parts)
            if (p.name != "REPRESENTATION_ITEM" && p.name != "GEOMETRIC_REPRESENTATION_ITEM") return &p;
        return nullptr;
    }

    static bool is(const Entity& e, std::string_view name) { return part(e, name) != nullptr; }

private:
    const Document& doc_;
    std::map<int, const Entity*> by_id_;
    mutable std::set<int> touched_;
};

std::string where(const Entity& e) { return "entity " + id_text(e.id) + " (" + e.parts.front().name + ")"; }

void require_count(const Part& p, const Entity& e, std::size_t n) {
    if (p.params.size() < n)
        refuse(where(e) + ": " + std::to_string(n) + " parameters expected, " +
               std::to_string(p.params.size()) + " found");
}

int ref_param(const Part& p, const Entity& e, std::size_t i) {
    if (i >= p.params.size() || p.params[i].type != Value::Type::Ref)
        refuse(where(e) + ": parameter " + std::to_string(i + 1) + " must be an entity reference");
    return p.params[i].ref;
}

std::optional<int> optional_ref(const Part& p, std::size_t i) {
    if (i >= p.params.size() || p.params[i].type != Value::Type::Ref) return std::nullopt;
    return p.params[i].ref;
}

double number_param(const Part& p, const Entity& e, std::size_t i) {
    if (i >= p.params.size() || p.params[i].type != Value::Type::Number)
        refuse(where(e) + ": parameter " + std::to_string(i + 1) + " must be a number");
    return p.params[i].number;
}

bool flag_param(const Part& p, const Entity& e, std::size_t i) {
    if (i >= p.params.size() || p.params[i].type != Value::Type::Enum ||
        (p.params[i].text != "T" && p.params[i].text != "F"))
        refuse(where(e) + ": parameter " + std::to_string(i + 1) + " must be .T. or .F.");
    return p.params[i].text == "T";
}

std::string string_param(const Part& p, const Entity& e, std::size_t i) {
    if (i >= p.params.size() || p.params[i].type != Value::Type::String)
        refuse(where(e) + ": parameter " + std::to_string(i + 1) + " must be a string");
    return p.params[i].text;
}

const std::vector<Value>& list_param(const Part& p, const Entity& e, std::size_t i) {
    if (i >= p.params.size() || p.params[i].type != Value::Type::List)
        refuse(where(e) + ": parameter " + std::to_string(i + 1) + " must be a list");
    return p.params[i].items;
}

// Unwraps an ORIENTED_* wrapper: (name, element, orientation) → the element.
int unwrap(const Graph& g, int id) {
    const Entity& e = g.entity(id);
    const Part* p = Graph::geometric(e);
    if (p != nullptr && p->name.compare(0, 9, "ORIENTED_") == 0) {
        // ORIENTED_EDGE(name, start, end, element, orientation); every other
        // ORIENTED_* wrapper: (name, element, orientation).
        require_count(*p, e, 2);
        return ref_param(*p, e, p->name == "ORIENTED_EDGE" ? 3 : 1);
    }
    return id;
}

// ---------------------------------------------------------------------------
// The units chain
// ---------------------------------------------------------------------------

struct Unit {
    std::string name;   // "MILLI.METRE", "METRE", "INCH", ...
    double factor{1.0}; // millimetres per unit
    double angle{1.0};  // radians per the context's angle unit
};

Unit unit_of(const Graph& g, int id, int depth) {
    if (depth > 8) refuse("unit " + id_text(id) + ": conversion chain deeper than 8");
    const Entity& u = g.entity(id);
    if (const Part* si = Graph::part(u, "SI_UNIT")) {
        require_count(*si, u, 2);
        const Value& name = si->params[1];
        if (name.type != Value::Type::Enum || name.text != "METRE")
            refuse("unit " + id_text(id) + ": a LENGTH_UNIT that is not a metre");
        const Value& prefix = si->params[0];
        std::string p = "$";
        if (prefix.type == Value::Type::Enum) p = prefix.text;
        else if (prefix.type != Value::Type::Null) refuse("unit " + id_text(id) + ": a malformed SI prefix");
        static const std::map<std::string, double> factors = {
            {"$", 1000.0},     {"MILLI", 1.0},       {"CENTI", 10.0},      {"DECI", 100.0},
            {"DECA", 10000.0}, {"HECTO", 100000.0},  {"KILO", 1000000.0},  {"MICRO", 0.001}};
        const auto it = factors.find(p);
        if (it == factors.end())
            refuse("unit " + id_text(id) + ": the SI prefix '" + p + "' is not in the reader's table");
        return {(p == "$" ? std::string("METRE") : p + ".METRE"), it->second};
    }
    if (const Part* cb = Graph::part(u, "CONVERSION_BASED_UNIT")) {
        require_count(*cb, u, 2);
        const std::string name = string_param(*cb, u, 0);
        const int measure_id = ref_param(*cb, u, 1);
        const Entity& m = g.entity(measure_id);
        const Part* mp = Graph::geometric(m);
        if (mp == nullptr || mp->name != "LENGTH_MEASURE_WITH_UNIT" || mp->params.size() < 2)
            refuse("unit " + id_text(id) + ": its conversion measure " + id_text(measure_id) +
                   " is not a LENGTH_MEASURE_WITH_UNIT");
        const Value& value = mp->params[0];
        double scale = 0.0;
        if (value.type == Value::Type::Typed && value.items.size() == 1 &&
            value.items[0].type == Value::Type::Number)
            scale = value.items[0].number;
        else if (value.type == Value::Type::Number)
            scale = value.number;
        else
            refuse("unit " + id_text(id) + ": its conversion measure has no numeric value");
        if (!(scale > 0.0)) refuse("unit " + id_text(id) + ": its conversion factor is not positive");
        const Unit base = unit_of(g, ref_param(*mp, m, 1), depth + 1);
        return {name, scale * base.factor};
    }
    refuse("unit " + id_text(id) + ": a LENGTH_UNIT of an unsupported form (" + u.parts.front().name + ")");
}

bool is_length_unit(const Entity& u) {
    if (Graph::is(u, "LENGTH_UNIT")) return true;
    const Part* si = Graph::part(u, "SI_UNIT");
    return si != nullptr && si->params.size() >= 2 && si->params[1].type == Value::Type::Enum &&
           si->params[1].text == "METRE";
}

// The context's plane-angle unit as a factor to radians (DEGREE → π/180);
// radians when the context declares none.
double context_angle_factor(const Graph& g, const Entity& ctx) {
    const Part* units = Graph::part(ctx, "GLOBAL_UNIT_ASSIGNED_CONTEXT");
    if (units == nullptr || units->params.empty()) return 1.0;
    for (const Value& v : list_param(*units, ctx, 0)) {
        if (v.type != Value::Type::Ref) continue;
        const Entity& u = g.entity(v.ref);
        const Part* si = Graph::part(u, "SI_UNIT");
        if (si != nullptr && si->params.size() >= 2 && si->params[1].type == Value::Type::Enum) {
            if (si->params[1].text == "RADIAN") return 1.0;
            continue;
        }
        const Part* cb = Graph::part(u, "CONVERSION_BASED_UNIT");
        if (cb == nullptr || Graph::part(u, "PLANE_ANGLE_UNIT") == nullptr) continue;
        require_count(*cb, u, 2);
        const Entity& m = g.entity(ref_param(*cb, u, 1));
        const Part* mp = Graph::geometric(m);
        if (mp == nullptr || mp->params.empty() || mp->params[0].type != Value::Type::Typed ||
            mp->params[0].items.empty() || mp->params[0].items[0].type != Value::Type::Number)
            refuse("unit " + id_text(u.id) + ": its angle conversion measure carries no number");
        const double factor = mp->params[0].items[0].number;
        if (!(factor > 0.0)) refuse("unit " + id_text(u.id) + ": its angle conversion factor is not positive");
        return factor;
    }
    return 1.0;
}

Unit context_length_unit(const Graph& g, const Entity& ctx) {
    const Part* units = Graph::part(ctx, "GLOBAL_UNIT_ASSIGNED_CONTEXT");
    if (units == nullptr || units->params.empty()) refuse("context " + id_text(ctx.id) + " declares no units");
    const std::vector<Value>& list = list_param(*units, ctx, 0);
    bool found = false;
    Unit unit;
    for (const Value& v : list) {
        if (v.type != Value::Type::Ref) continue;
        const Entity& u = g.entity(v.ref);
        if (!is_length_unit(u)) continue;
        const Unit candidate = unit_of(g, u.id, 0);
        if (found && !(std::abs(candidate.factor - unit.factor) <= 1e-15 * unit.factor))
            refuse("context " + id_text(ctx.id) + " declares two different length units");
        found = true;
        unit = candidate;
    }
    if (!found) refuse("context " + id_text(ctx.id) + " declares no length unit");
    return unit;
}

Unit length_unit(const Graph& g, const std::vector<int>& roots) {
    // The representations that carry the roots: their contexts decide.
    std::set<int> contexts;
    std::vector<int> all_contexts;
    for (const Entity& e : g.all()) {
        if (Graph::part(e, "GEOMETRIC_REPRESENTATION_CONTEXT") != nullptr &&
            Graph::part(e, "GLOBAL_UNIT_ASSIGNED_CONTEXT") != nullptr)
            all_contexts.push_back(e.id);
        const Part* rep = Graph::part_suffix(e, "SHAPE_REPRESENTATION");
        if (rep == nullptr || rep->params.size() < 3) continue;
        bool carries = false;
        for (const Value& v : list_param(*rep, e, 1))
            if (v.type == Value::Type::Ref && std::find(roots.begin(), roots.end(), v.ref) != roots.end())
                carries = true;
        if (carries) contexts.insert(ref_param(*rep, e, 2));
    }
    if (contexts.empty()) contexts.insert(all_contexts.begin(), all_contexts.end());
    if (contexts.empty()) refuse("no geometric representation context: the length unit is undeclared");
    bool found = false;
    Unit unit;
    for (const int id : contexts) {
        const Entity& ctx = g.entity(id);
        if (Graph::part(ctx, "GLOBAL_UNIT_ASSIGNED_CONTEXT") == nullptr)
            refuse("context " + id_text(id) + " is not a geometric context with units");
        Unit candidate = context_length_unit(g, ctx);
        candidate.angle = context_angle_factor(g, ctx);
        if (found && !(std::abs(candidate.factor - unit.factor) <= 1e-15 * unit.factor))
            refuse("the geometric contexts declare two different length units (" + fixed(unit.factor) + " and " +
                   fixed(candidate.factor) + " mm)");
        found = true;
        unit = candidate;
    }
    return unit;
}

// ---------------------------------------------------------------------------
// Geometry: placements, surfaces, curves
// ---------------------------------------------------------------------------

struct Placement {
    math::Vec3d location{};
    math::Vec3d axis{0.0, 0.0, 1.0};
    math::Vec3d ref_dir{1.0, 0.0, 0.0};
};

math::Vec3d read_point(const Graph& g, int id, double scale, const std::string& who) {
    const Entity& e = g.entity(id);
    const Part* p = Graph::geometric(e);
    if (p == nullptr || p->name != "CARTESIAN_POINT")
        refuse(who + ": " + id_text(id) + " is not a CARTESIAN_POINT");
    const std::vector<Value>& c = list_param(*p, e, 1);
    if (c.size() != 3) refuse(who + ": " + id_text(id) + " is not a 3D point");
    for (const Value& v : c)
        if (v.type != Value::Type::Number) refuse(who + ": " + id_text(id) + " holds a non-numeric coordinate");
    return {c[0].number * scale, c[1].number * scale, c[2].number * scale};
}

math::Vec3d read_direction(const Graph& g, int id, const std::string& who) {
    const Entity& e = g.entity(id);
    const Part* p = Graph::geometric(e);
    if (p == nullptr || p->name != "DIRECTION") refuse(who + ": " + id_text(id) + " is not a DIRECTION");
    const std::vector<Value>& c = list_param(*p, e, 1);
    if (c.size() != 3) refuse(who + ": " + id_text(id) + " is not a 3D direction");
    for (const Value& v : c)
        if (v.type != Value::Type::Number) refuse(who + ": " + id_text(id) + " holds a non-numeric ratio");
    const math::Vec3d d{c[0].number, c[1].number, c[2].number};
    if (!(d.length() > 0.0) || !std::isfinite(d.length())) refuse(who + ": " + id_text(id) + " is a zero direction");
    return d.normalized();
}

// The reference direction of a placement that declares none — the
// oracle's own rule (gp_Ax2's constructor), reproduced so the dumps and
// the reader agree on a circle's parameter zero.
math::Vec3d default_ref_dir(const math::Vec3d& v) {
    const double a = std::abs(v.x), b = std::abs(v.y), c = std::abs(v.z);
    math::Vec3d vy{};
    if (b <= a && b <= c) {
        if (a > c) vy = {-v.z, 0.0, v.x};
        else vy = {v.z, 0.0, -v.x};
    } else if (a <= b && a <= c) {
        if (b > c) vy = {0.0, -v.z, v.y};
        else vy = {0.0, v.z, -v.y};
    } else {
        if (a > b) vy = {-v.y, v.x, 0.0};
        else vy = {v.y, -v.x, 0.0};
    }
    return vy.normalized();
}

Placement read_placement(const Graph& g, int id, double scale, const std::string& who) {
    const Entity& e = g.entity(id);
    const Part* p = Graph::geometric(e);
    if (p == nullptr || p->name != "AXIS2_PLACEMENT_3D")
        refuse(who + ": " + id_text(id) + " is not an AXIS2_PLACEMENT_3D");
    require_count(*p, e, 2);
    Placement pl;
    pl.location = read_point(g, ref_param(*p, e, 1), scale, who);
    if (const auto axis = optional_ref(*p, 2)) pl.axis = read_direction(g, *axis, who);
    if (const auto ref = optional_ref(*p, 3)) pl.ref_dir = read_direction(g, *ref, who);
    else pl.ref_dir = default_ref_dir(pl.axis);
    pl.ref_dir = pl.ref_dir - pl.axis * pl.ref_dir.dot(pl.axis);
    if (!(pl.ref_dir.length() > 0.0) || !std::isfinite(pl.ref_dir.length()))
        refuse(who + ": " + id_text(id) + " has a reference direction parallel to its axis");
    pl.ref_dir = pl.ref_dir.normalized();
    return pl;
}

// The most specific name of a complex surface entity.
std::string complex_surface_name(const Entity& e) {
    std::string best;
    for (const Part& p : e.parts)
        if (p.name.find("SURFACE") != std::string::npos && p.name.size() > best.size()) best = p.name;
    return best.empty() ? std::string("COMPLEX_ENTITY") : best;
}

SurfaceRecord read_surface(const Graph& g, int id, double scale, double angle) {
    const Entity& e = g.entity(id);
    const Part* p = Graph::geometric(e);
    SurfaceRecord s;
    const std::string who = "surface " + id_text(id);
    if (p == nullptr) {
        s.entity = complex_surface_name(e);
        return s;
    }
    s.entity = e.parts.size() == 1 ? p->name : complex_surface_name(e);
    if (p->name == "PLANE") {
        require_count(*p, e, 2);
        const Placement pl = read_placement(g, ref_param(*p, e, 1), scale, who);
        s.kind = SurfaceRecord::Kind::Plane;
        s.origin = pl.location;
        s.normal = pl.axis;
    } else if (p->name == "CYLINDRICAL_SURFACE") {
        require_count(*p, e, 3);
        const Placement pl = read_placement(g, ref_param(*p, e, 1), scale, who);
        s.kind = SurfaceRecord::Kind::Cylinder;
        s.origin = pl.location;
        s.axis = pl.axis;
        s.radius = number_param(*p, e, 2) * scale;
        if (!(s.radius > 0.0)) refuse(who + ": the radius is not positive");
    } else if (p->name == "CONICAL_SURFACE") {
        require_count(*p, e, 4);
        const Placement pl = read_placement(g, ref_param(*p, e, 1), scale, who);
        s.kind = SurfaceRecord::Kind::Cone;
        s.origin = pl.location;
        s.axis = pl.axis;
        s.ref_radius = number_param(*p, e, 2) * scale;
        s.tan_semi_angle = std::tan(number_param(*p, e, 3) * angle);
        if (s.ref_radius < 0.0) refuse(who + ": the reference radius is negative");
    } else if (p->name == "SPHERICAL_SURFACE") {
        require_count(*p, e, 3);
        const Placement pl = read_placement(g, ref_param(*p, e, 1), scale, who);
        s.kind = SurfaceRecord::Kind::Sphere;
        s.origin = pl.location;
        s.pole = pl.axis;
        s.azimuth = pl.ref_dir;
        s.radius = number_param(*p, e, 2) * scale;
        if (!(s.radius > 0.0)) refuse(who + ": the radius is not positive");
    } else if (p->name == "TOROIDAL_SURFACE") {
        require_count(*p, e, 4);
        const Placement pl = read_placement(g, ref_param(*p, e, 1), scale, who);
        s.kind = SurfaceRecord::Kind::Torus;
        s.origin = pl.location;
        s.axis = pl.axis;
        s.major_radius = number_param(*p, e, 2) * scale;
        s.minor_radius = number_param(*p, e, 3) * scale;
        if (!(s.major_radius > 0.0) || !(s.minor_radius > 0.0))
            refuse(who + ": the radii are not positive");
    }
    return s;
}

std::string axis_name(const math::Vec3d& axis) {
    const math::Vec3d a = axis.normalized();
    if (std::abs(std::abs(a.y) - 1.0) <= 1e-9) return "axis Y";
    if (std::abs(std::abs(a.z) - 1.0) <= 1e-9) return "axis Z";
    if (std::abs(std::abs(a.x) - 1.0) <= 1e-9) return "axis X";
    return "an oblique axis";
}

bool axis_is(const math::Vec3d& axis, const math::Vec3d& want) {
    return std::abs(axis.normalized().dot(want)) >= kPlacementCos;
}

// The face's extent along its surface's axis (the axial coordinate of
// its edges' samples), for the finite kernel classes.
struct AxialExtent {
    bool empty{true};
    double lo{0.0}, hi{0.0};
    void add(double v) {
        if (empty) {
            lo = hi = v;
            empty = false;
        } else {
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
    }
};

// The surface at the record's placement through its public class, or
// nullptr with the gap's name in `gap` (the S11 harness's own table).
std::shared_ptr<brep::SurfaceGeometry> place_surface(const SurfaceRecord& s, const AxialExtent& extent,
                                                     std::string& gap) {
    gap.clear();
    if (s.kind == SurfaceRecord::Kind::Plane)
        return std::make_shared<brep::PlaneSurface>(s.origin, s.normal);
    if (s.kind == SurfaceRecord::Kind::Sphere)
        return std::make_shared<brep::SphereSurface>(s.radius, s.origin, s.pole, s.azimuth);
    const double lo = extent.empty ? 0.0 : extent.lo;
    const double hi = extent.empty ? lo + 1.0 : extent.hi;
    if (s.kind == SurfaceRecord::Kind::Cylinder) {
        const math::Vec3d base = s.origin + s.axis * lo;
        if (axis_is(s.axis, {0.0, 1.0, 0.0}))
            return std::make_shared<brep::CylinderSurface>(s.radius, std::max(hi - lo, kExactBand), s.origin);
        if (axis_is(s.axis, {0.0, 0.0, 1.0}))
            return std::make_shared<brep::CylinderZSurface>(math::Vec2d{s.origin.x, s.origin.y}, s.radius,
                                                            base.z, +1);
        if (axis_is(s.axis, {1.0, 0.0, 0.0}))
            return std::make_shared<brep::CylinderXSurface>(s.radius, base.x, s.origin.y, s.origin.z);
        gap = "cylinder with " + axis_name(s.axis) + ": no public class places it (the API gap)";
        return nullptr;
    }
    if (s.kind == SurfaceRecord::Kind::Cone) {
        const math::Vec3d narrowing = s.axis * (s.tan_semi_angle > 0.0 ? -1.0 : 1.0);
        if (!axis_is(narrowing, {0.0, 1.0, 0.0})) {
            gap = "cone with " + axis_name(s.axis) + " that does not narrow along +Y: no public class places it (the API gap)";
            return nullptr;
        }
        // The base sits at the widest section the face reaches; the
        // kernel's cone narrows from it to the apex along +Y.
        const double v_base = s.tan_semi_angle > 0.0 ? hi : lo;
        const double base = s.ref_radius + v_base * s.tan_semi_angle;
        const double height = std::abs(s.tan_semi_angle) > 0.0 ? base / std::abs(s.tan_semi_angle) : 0.0;
        if (!(base > 0.0) || !(height > 0.0) || !std::isfinite(height)) {
            gap = "cone whose widest section is not a positive radius";
            return nullptr;
        }
        return std::make_shared<brep::ConeSurface>(base, height, s.origin + s.axis * v_base);
    }
    if (s.kind == SurfaceRecord::Kind::Torus) {
        if (axis_is(s.axis, {0.0, 1.0, 0.0}))
            return std::make_shared<brep::TorusSurface>(s.major_radius, s.minor_radius, s.origin);
        if (axis_is(s.axis, {0.0, 0.0, 1.0}))
            return std::make_shared<brep::TorusZSurface>(math::Vec2d{s.origin.x, s.origin.y}, s.major_radius,
                                                         s.minor_radius, s.origin.z);
        gap = "torus with " + axis_name(s.axis) + ": no public class places it (the API gap)";
        return nullptr;
    }
    gap = "surface kind " + s.entity + " is not in the kernel vocabulary";
    return nullptr;
}

// A curve entity with its wrapper chain unwrapped: TRIMMED_CURVE and
// SURFACE_CURVE / SEAM_CURVE hand down their basis (the 3D curve is the
// authority, ADR-0051's rule); a TRIMMED_CURVE with sense .F. reverses.
struct CurveEntity {
    const Entity* entity{nullptr};
    const Part* part{nullptr};
    bool reversed{false};
};

CurveEntity curve_entity(const Graph& g, int id, const std::string& who, int depth) {
    if (depth > 4) refuse(who + ": the curve's wrapper chain is deeper than 4");
    const Entity& e = g.entity(id);
    const Part* p = Graph::geometric(e);
    if (p == nullptr) return {&e, nullptr, false};
    if (p->name == "TRIMMED_CURVE") {
        // (name, basis_curve, trim_1, trim_2, sense, master_representation)
        require_count(*p, e, 5);
        const bool reversed = !flag_param(*p, e, 4);
        CurveEntity inner = curve_entity(g, ref_param(*p, e, 1), who, depth + 1);
        inner.reversed = inner.reversed != reversed;
        return inner;
    }
    if (p->name == "SURFACE_CURVE" || p->name == "SEAM_CURVE") {
        // (name, curve_3d, associated_geometry, master_representation)
        require_count(*p, e, 2);
        return curve_entity(g, ref_param(*p, e, 1), who, depth + 1);
    }
    if (e.parts.size() > 1) {
        // A complex B-spline: the B_SPLINE_CURVE_WITH_KNOTS part carries
        // the geometry; its bases ride along.
        for (const Part& q : e.parts)
            if (q.name == "B_SPLINE_CURVE_WITH_KNOTS") p = &q;
    }
    return {&e, p, false};
}

CurveRecord read_curve(const Graph& g, const CurveEntity& ce, double scale, const std::string& who) {
    CurveRecord c;
    const Entity& e = *ce.entity;
    const Part* p = ce.part;
    if (p == nullptr) {
        c.entity = e.parts.front().name;
        return c;
    }
    c.entity = p->name;
    if (p->name == "LINE") {
        require_count(*p, e, 3);
        c.kind = CurveRecord::Kind::Line;
        c.location = read_point(g, ref_param(*p, e, 1), scale, who);
        const Entity& v = g.entity(ref_param(*p, e, 2));
        const Part* vp = Graph::geometric(v);
        if (vp == nullptr || vp->name != "VECTOR") refuse(who + ": " + id_text(v.id) + " is not a VECTOR");
        require_count(*vp, v, 2);
        c.direction = read_direction(g, ref_param(*vp, v, 1), who);
    } else if (p->name == "CIRCLE") {
        require_count(*p, e, 3);
        const Placement pl = read_placement(g, ref_param(*p, e, 1), scale, who);
        c.kind = CurveRecord::Kind::Circle;
        c.location = pl.location;
        c.axis = pl.axis;
        c.x_dir = pl.ref_dir;
        c.radius = number_param(*p, e, 2) * scale;
        if (!(c.radius > 0.0)) refuse(who + ": the radius is not positive");
    } else if (p->name == "ELLIPSE") {
        require_count(*p, e, 4);
        const Placement pl = read_placement(g, ref_param(*p, e, 1), scale, who);
        c.kind = CurveRecord::Kind::Ellipse;
        c.location = pl.location;
        c.axis = pl.axis;
        const double semi1 = number_param(*p, e, 2) * scale;
        const double semi2 = number_param(*p, e, 3) * scale;
        if (!(semi1 > 0.0) || !(semi2 > 0.0)) refuse(who + ": the semi-axes are not positive");
        // The oracle's frame: the major axis along x (the oracle swaps the
        // axes when the file's first semi-axis is the minor one).
        if (semi1 >= semi2) {
            c.x_dir = pl.ref_dir;
            c.major_radius = semi1;
            c.minor_radius = semi2;
        } else {
            c.x_dir = pl.axis.cross(pl.ref_dir).normalized();
            c.major_radius = semi2;
            c.minor_radius = semi1;
        }
    } else if (p->name == "B_SPLINE_CURVE_WITH_KNOTS") {
        // The simple entity carries all nine attributes; inside a complex
        // entity the part may carry its own three (multiplicities, knots,
        // spec) beside the B_SPLINE_CURVE part's six.
        const Part* bsc = Graph::part(e, "B_SPLINE_CURVE");
        const bool split = bsc != nullptr && p->params.size() == 3;
        const Part& head = split ? *bsc : *p;
        // The complex form carries the name in REPRESENTATION_ITEM (the oracle's
        // writer: five parameters) or before the degree (other writers: six).
        const std::size_t h0 = split ? (head.params.size() >= 6 ? 1 : 0) : 1;
        require_count(head, e, h0 + 5);
        require_count(*p, e, split ? 3 : 9);
        const double degree = number_param(head, e, h0);
        if (!(degree >= 1.0) || degree != std::floor(degree) ||
            degree > static_cast<double>(brep::BSpline3::kMaxDegree))
            refuse(who + ": degree " + fixed(degree) + " is outside the kernel's bound [1, 10]");
        c.kind = CurveRecord::Kind::BSpline;
        c.degree = static_cast<std::size_t>(degree);
        for (const Value& v : list_param(head, e, h0 + 1)) {
            if (v.type != Value::Type::Ref) refuse(who + ": a control point is not an entity reference");
            c.poles.push_back(read_point(g, v.ref, scale, who));
        }
        const std::size_t k0 = split ? 0 : 6;
        const std::vector<Value>& mults = list_param(*p, e, k0);
        const std::vector<Value>& knots = list_param(*p, e, k0 + 1);
        if (mults.size() != knots.size()) refuse(who + ": knot and multiplicity counts differ");
        for (std::size_t i = 0; i < knots.size(); ++i) {
            if (mults[i].type != Value::Type::Number || knots[i].type != Value::Type::Number)
                refuse(who + ": a knot or a multiplicity is not a number");
            const double m = mults[i].number;
            if (!(m >= 1.0) || m != std::floor(m) || m > 64.0)
                refuse(who + ": a knot multiplicity is not an integer in [1, 64]");
            for (int k = 0; k < static_cast<int>(m); ++k) c.knots.push_back(knots[i].number);
        }
        if (const Part* rat = Graph::part(e, "RATIONAL_B_SPLINE_CURVE")) {
            // (name, weights) or — in the oracle's own shape — (weights) alone.
            const std::size_t w0 = rat->params.size() >= 2 && rat->params[0].type == Value::Type::String ? 1 : 0;
            for (const Value& w : list_param(*rat, e, w0)) {
                if (w.type != Value::Type::Number || !(w.number > 0.0))
                    refuse(who + ": a weight is not a positive number");
                c.weights.push_back(w.number);
            }
        }
        if (c.weights.empty()) c.weights.assign(c.poles.size(), 1.0);
        if (c.weights.size() != c.poles.size()) refuse(who + ": weight and control point counts differ");
        if (c.knots.size() != c.poles.size() + c.degree + 1)
            refuse(who + ": knot count " + std::to_string(c.knots.size()) + " != n + degree + 1");
    }
    return c;
}

// The nearest parameter of a point on the curve over [a, b]: a coarse
// scan, then a golden-section refinement.
double nearest_parameter(const CurveRecord& c, const math::Vec3d& p, double a, double b) {
    constexpr int kScan = 2048;
    double best_t = a;
    double best_d = std::numeric_limits<double>::infinity();
    const double step = (b - a) / static_cast<double>(kScan);
    for (int i = 0; i <= kScan; ++i) {
        const double t = a + step * static_cast<double>(i);
        const double d = (c.evaluate(t) - p).length_sq();
        if (d < best_d) {
            best_d = d;
            best_t = t;
        }
    }
    double lo = std::max(a, best_t - step);
    double hi = std::min(b, best_t + step);
    constexpr double gr = 0.6180339887498949;
    double x1 = hi - gr * (hi - lo), x2 = lo + gr * (hi - lo);
    double f1 = (c.evaluate(x1) - p).length_sq();
    double f2 = (c.evaluate(x2) - p).length_sq();
    for (int it = 0; it < 80 && hi - lo > 1e-15 * (1.0 + std::abs(a) + std::abs(b)); ++it) {
        if (f1 < f2) {
            hi = x2;
            x2 = x1;
            f2 = f1;
            x1 = hi - gr * (hi - lo);
            f1 = (c.evaluate(x1) - p).length_sq();
        } else {
            lo = x1;
            x1 = x2;
            f1 = f2;
            x2 = lo + gr * (hi - lo);
            f2 = (c.evaluate(x2) - p).length_sq();
        }
    }
    return 0.5 * (lo + hi);
}

// The edge's parameter range along the curve's own positive direction:
// the arc that runs from `p_start` to `p_end` (both the curve's points).
void set_parameter_range(CurveRecord& c, const math::Vec3d& p_start, const math::Vec3d& p_end) {
    switch (c.kind) {
    case CurveRecord::Kind::Line: {
        double t0 = (p_start - c.location).dot(c.direction);
        double t1 = (p_end - c.location).dot(c.direction);
        if (t0 > t1) std::swap(t0, t1);
        c.t0 = t0;
        c.t1 = t1;
        return;
    }
    case CurveRecord::Kind::Circle:
    case CurveRecord::Kind::Ellipse: {
        // The parametric angle of a point on the curve: for an ellipse the
        // radial angle is NOT the parameter (near the major axis' end the
        // two differ by b/a); divide by the semi-axes first.
        const math::Vec3d y_dir = c.axis.cross(c.x_dir);
        const double a = c.kind == CurveRecord::Kind::Circle ? c.radius : c.major_radius;
        const double b = c.kind == CurveRecord::Kind::Circle ? c.radius : c.minor_radius;
        auto param = [&](const math::Vec3d& p) {
            const math::Vec3d d = p - c.location;
            return std::atan2(d.dot(y_dir) / b, d.dot(c.x_dir) / a);
        };
        if ((p_start - p_end).length() <= kExactBand) {
            c.t0 = 0.0;
            c.t1 = kTwoPi;
            return;
        }
        c.t0 = param(p_start);
        c.t1 = param(p_end);
        while (c.t1 <= c.t0) c.t1 += kTwoPi;
        return;
    }
    case CurveRecord::Kind::BSpline: {
        const brep::BSpline3 spline(c.degree, c.knots, c.poles, c.weights);
        const double lo = spline.domain_lo();
        const double hi = spline.domain_hi();
        if ((p_start - p_end).length() <= kExactBand) {
            c.t0 = lo;
            c.t1 = hi;
            return;
        }
        double t0 = nearest_parameter(c, p_start, lo, hi);
        double t1 = nearest_parameter(c, p_end, lo, hi);
        if (t0 > t1) std::swap(t0, t1);
        c.t0 = t0;
        c.t1 = t1;
        return;
    }
    case CurveRecord::Kind::None:
        return;
    }
}

// ---------------------------------------------------------------------------
// The writer's helpers
// ---------------------------------------------------------------------------

class Emitter {
public:
    int add(std::string body) {
        bodies_.push_back(std::move(body));
        return static_cast<int>(bodies_.size());
    }

    std::string serialize() const {
        std::string out;
        for (std::size_t i = 0; i < bodies_.size(); ++i)
            out += "#" + std::to_string(i + 1) + " = " + bodies_[i] + ";\n";
        return out;
    }

private:
    std::vector<std::string> bodies_;
};

int emit_point(Emitter& e, const math::Vec3d& p) {
    return e.add("CARTESIAN_POINT('',(" + fixed(p.x) + "," + fixed(p.y) + "," + fixed(p.z) + "))");
}

int emit_direction(Emitter& e, const math::Vec3d& d) {
    return e.add("DIRECTION('',(" + fixed(d.x) + "," + fixed(d.y) + "," + fixed(d.z) + "))");
}

int emit_placement(Emitter& e, const math::Vec3d& loc, const math::Vec3d& axis, const math::Vec3d& ref) {
    const int p = emit_point(e, loc);
    const int a = emit_direction(e, axis);
    const int r = emit_direction(e, ref);
    return e.add("AXIS2_PLACEMENT_3D(''," + id_text(p) + "," + id_text(a) + "," + id_text(r) + ")");
}

std::string list_of(const std::vector<int>& ids) {
    std::string s = "(";
    for (std::size_t i = 0; i < ids.size(); ++i) s += (i ? "," : "") + id_text(ids[i]);
    return s + ")";
}

std::string number_list(const std::vector<double>& v) {
    std::string s = "(";
    for (std::size_t i = 0; i < v.size(); ++i) s += (i ? "," : "") + fixed(v[i]);
    return s + ")";
}

// The surface as the writer emits it: a placement and its parameters.
struct SurfOut {
    SurfaceRecord::Kind kind{SurfaceRecord::Kind::NotKernel};
    math::Vec3d loc{}, axis{0.0, 1.0, 0.0}, ref{1.0, 0.0, 0.0};
    double r{0.0}, r2{0.0}, semi{0.0};
    std::string refusal;
};

struct SurfaceWriter : brep::SurfaceVisitor {
    SurfOut o;

    void visit(const brep::PlaneSurface& s) override {
        o.kind = SurfaceRecord::Kind::Plane;
        o.loc = s.origin();
        o.axis = s.normal_vec();
        o.ref = s.u_axis();
    }
    void visit(const brep::CylinderSurface& s) override {
        o.kind = SurfaceRecord::Kind::Cylinder;
        o.loc = s.origin();
        o.axis = {0.0, 1.0, 0.0};
        o.ref = {1.0, 0.0, 0.0};
        o.r = s.radius();
    }
    void visit(const brep::CylinderZSurface& s) override {
        o.kind = SurfaceRecord::Kind::Cylinder;
        o.loc = {s.axis_center().x, s.axis_center().y, s.z_base()};
        o.axis = {0.0, 0.0, 1.0};
        o.ref = {1.0, 0.0, 0.0};
        o.r = s.radius();
    }
    void visit(const brep::CylinderXSurface& s) override {
        o.kind = SurfaceRecord::Kind::Cylinder;
        o.loc = {s.x_base(), s.axis_y(), s.axis_z()};
        o.axis = {1.0, 0.0, 0.0};
        o.ref = {0.0, 0.0, 1.0};
        o.r = s.radius();
    }
    void visit(const brep::CylinderYSurface& s) override {
        o.kind = SurfaceRecord::Kind::Cylinder;
        o.loc = {s.axis_x(), s.y_base(), s.axis_z()};
        o.axis = {0.0, 1.0, 0.0};
        o.ref = {1.0, 0.0, 0.0};
        o.r = s.radius();
    }
    void visit(const brep::SphereSurface& s) override {
        o.kind = SurfaceRecord::Kind::Sphere;
        o.loc = s.origin();
        o.axis = s.pole();
        o.ref = s.azimuth();
        o.r = s.radius();
    }
    void visit(const brep::ConeSurface& s) override {
        o.kind = SurfaceRecord::Kind::Cone;
        o.loc = s.origin();
        o.axis = {0.0, 1.0, 0.0};
        o.ref = {1.0, 0.0, 0.0};
        o.r = s.base_radius();
        // The kernel's cone narrows along +Y: the radius decreases with
        // the parameter, a negative tangent in STEP's convention.
        if (!(s.height() > 0.0) || !(s.base_radius() > 0.0)) {
            o.refusal = "a cone with a non-positive height or base radius";
            return;
        }
        o.semi = -std::atan(s.base_radius() / s.height());
    }
    void visit(const brep::TorusSurface& s) override {
        o.kind = SurfaceRecord::Kind::Torus;
        o.loc = s.origin();
        o.axis = {0.0, 1.0, 0.0};
        o.ref = {1.0, 0.0, 0.0};
        o.r = s.major_radius();
        o.r2 = s.minor_radius();
    }
    void visit(const brep::TorusZSurface& s) override {
        o.kind = SurfaceRecord::Kind::Torus;
        o.loc = {s.axis_center().x, s.axis_center().y, s.z_center()};
        o.axis = {0.0, 0.0, 1.0};
        o.ref = {1.0, 0.0, 0.0};
        o.r = s.major_radius();
        o.r2 = s.minor_radius();
    }

protected:
    void unhandled() override {
        o.kind = SurfaceRecord::Kind::NotKernel;
        o.refusal = "the face's surface is not one of the kernel's analytic classes";
    }
};

int emit_surface(Emitter& e, const SurfOut& s) {
    const int pl = emit_placement(e, s.loc, s.axis, s.ref);
    switch (s.kind) {
    case SurfaceRecord::Kind::Plane:
        return e.add("PLANE(''," + id_text(pl) + ")");
    case SurfaceRecord::Kind::Cylinder:
        return e.add("CYLINDRICAL_SURFACE(''," + id_text(pl) + "," + fixed(s.r) + ")");
    case SurfaceRecord::Kind::Sphere:
        return e.add("SPHERICAL_SURFACE(''," + id_text(pl) + "," + fixed(s.r) + ")");
    case SurfaceRecord::Kind::Cone:
        return e.add("CONICAL_SURFACE(''," + id_text(pl) + "," + fixed(s.r) + "," + fixed(s.semi) + ")");
    case SurfaceRecord::Kind::Torus:
        return e.add("TOROIDAL_SURFACE(''," + id_text(pl) + "," + fixed(s.r) + "," + fixed(s.r2) + ")");
    case SurfaceRecord::Kind::NotKernel:
        break;
    }
    throw StepError("step: an unplaced surface cannot be written");
}

// The distinct knots and their multiplicities.
void knot_table(const std::vector<double>& knots, std::vector<double>& distinct, std::vector<int>& mults) {
    for (const double u : knots) {
        if (!distinct.empty() && u == distinct.back()) {
            ++mults.back();
        } else {
            distinct.push_back(u);
            mults.push_back(1);
        }
    }
}

int emit_curve(Emitter& e, const CurveRecord& c, brep::EdgeId edge) {
    switch (c.kind) {
    case CurveRecord::Kind::Line: {
        const int p = emit_point(e, c.location);
        const int d = emit_direction(e, c.direction);
        const int v = e.add("VECTOR(''," + id_text(d) + ",1.)");
        return e.add("LINE(''," + id_text(p) + "," + id_text(v) + ")");
    }
    case CurveRecord::Kind::Circle: {
        const int pl = emit_placement(e, c.location, c.axis, c.x_dir);
        return e.add("CIRCLE(''," + id_text(pl) + "," + fixed(c.radius) + ")");
    }
    case CurveRecord::Kind::Ellipse: {
        const int pl = emit_placement(e, c.location, c.axis, c.x_dir);
        return e.add("ELLIPSE(''," + id_text(pl) + "," + fixed(c.major_radius) + "," + fixed(c.minor_radius) +
                     ")");
    }
    case CurveRecord::Kind::BSpline: {
        if (c.poles.size() <= c.degree || c.degree == 0 ||
            c.knots.size() != c.poles.size() + c.degree + 1 || c.weights.size() != c.poles.size())
            throw StepError("step: write: edge " + std::to_string(edge) + ": the B-spline is malformed");
        std::vector<int> poles;
        for (const math::Vec3d& p : c.poles) poles.push_back(emit_point(e, p));
        std::vector<double> distinct;
        std::vector<int> mults;
        knot_table(c.knots, distinct, mults);
        bool rational = false;
        for (const double w : c.weights)
            if (w != 1.0) rational = true;
        std::string mult_text = "(";
        for (std::size_t i = 0; i < mults.size(); ++i)
            mult_text += (i ? "," : "") + std::to_string(mults[i]);
        mult_text += ")";
        // The closed flag: a periodic spline repeats its first `degree`
        // poles at the end (the kernel's own periodic identity).
        const bool closed = c.poles.size() > c.degree && c.poles.front() == c.poles[c.poles.size() - c.degree];
        if (!rational)
            return e.add("B_SPLINE_CURVE_WITH_KNOTS(''," + std::to_string(c.degree) + "," + list_of(poles) +
                         ",.UNSPECIFIED.,." + (closed ? "T" : "F") + ".,.F.," + mult_text + "," +
                         number_list(distinct) + ",.UNSPECIFIED.)");
        // The complex entity in the oracle's own shape (its writer): the
        // name rides in REPRESENTATION_ITEM, the knot part carries its three.
        return e.add("(BOUNDED_CURVE()B_SPLINE_CURVE(" + std::to_string(c.degree) + "," + list_of(poles) +
                     ",.UNSPECIFIED.,." + (closed ? "T" : "F") + ".,.F.)B_SPLINE_CURVE_WITH_KNOTS(" + mult_text +
                     "," + number_list(distinct) + ",.UNSPECIFIED.)CURVE()GEOMETRIC_REPRESENTATION_ITEM()RATIONAL_B_SPLINE_CURVE(" +
                     number_list(c.weights) + ")REPRESENTATION_ITEM(''))");
    }
    case CurveRecord::Kind::None:
        break;
    }
    throw StepError("step: write: edge " + std::to_string(edge) + ": the curve has no geometry");
}

// Samples a p-curve on its face's surface — the kernel's own edge, as
// the kernel carries it.
std::vector<math::Vec3d> sample_pcurve(const brep::PCurve& pc, const brep::SurfaceGeometry& surface, int n) {
    std::vector<math::Vec3d> pts;
    for (int i = 0; i <= n; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(n);
        math::Vec2d uv{};
        if (pc.kind == brep::PCurve::Kind::Segment) {
            uv = pc.segment.a + (pc.segment.b - pc.segment.a) * t;
        } else if (pc.kind == brep::PCurve::Kind::Arc) {
            const double ang = pc.arc.start_angle + pc.arc.sweep * t;
            uv = pc.arc.center + math::Vec2d{std::cos(ang), std::sin(ang)} * pc.arc.radius;
        } else {
            uv = pc.circle.center + math::Vec2d{std::cos(kTwoPi * t), std::sin(kTwoPi * t)} * pc.circle.radius;
        }
        pts.push_back(surface.evaluate(uv.x, uv.y));
    }
    return pts;
}

// A line or a circle through the samples, when the samples lie on one
// (in traversal order). False when they lie on neither.
bool conic_through(const std::vector<math::Vec3d>& pts, CurveRecord& c) {
    const std::size_t n = pts.size();
    if (n < 5) return false;
    const math::Vec3d& p0 = pts.front();
    const math::Vec3d& p1 = pts.back();
    double reach = 0.0;
    for (const math::Vec3d& p : pts) reach = std::max(reach, (p - p0).length());
    const double band = 1e-12 * std::max(1.0, reach);
    const math::Vec3d chord = p1 - p0;
    if (chord.length() > band) {
        const math::Vec3d dir = chord.normalized();
        bool collinear = true;
        for (const math::Vec3d& p : pts) {
            const math::Vec3d d = p - p0;
            if ((d - dir * d.dot(dir)).length() > band) {
                collinear = false;
                break;
            }
        }
        if (collinear) {
            c.kind = CurveRecord::Kind::Line;
            c.location = p0;
            c.direction = dir;
            return true;
        }
    }
    // The circle through the first, a quarter and the middle sample.
    const math::Vec3d u = pts[n / 2] - p0;
    const math::Vec3d v = pts[n / 4] - p0;
    const math::Vec3d nrm = u.cross(v);
    if (!(nrm.length() > 1e-14 * reach * reach)) return false;
    const math::Vec3d normal = nrm.normalized();
    const math::Vec3d w = normal.cross(u);
    const double beta = (v.length_sq() - u.dot(v)) / (2.0 * w.dot(v));
    const math::Vec3d center = p0 + u * 0.5 + w * beta;
    const double radius = std::sqrt(u.length_sq() * 0.25 + beta * beta * w.length_sq());
    if (!(radius > 0.0) || !std::isfinite(radius)) return false;
    for (const math::Vec3d& p : pts) {
        const math::Vec3d d = p - center;
        const double h = d.dot(normal);
        const double rho = std::sqrt(std::max(0.0, d.length_sq() - h * h));
        if (std::abs(rho - radius) > kExactBand * std::max(1.0, radius) || std::abs(h) > kExactBand) return false;
    }
    // The axis: the traversal turns counter-clockwise around it.
    const math::Vec3d early = pts[1] - center;
    const math::Vec3d middle = pts[n / 2] - center;
    c.kind = CurveRecord::Kind::Circle;
    c.location = center;
    c.axis = early.cross(middle).dot(normal) > 0.0 ? normal : normal * -1.0;
    c.x_dir = (p0 - center).normalized();
    c.radius = radius;
    return true;
}

// The distance of a point from a derived curve (the coedge cross-check).
double distance_to_curve(const CurveRecord& c, const math::Vec3d& p) {
    if (c.kind == CurveRecord::Kind::Line) {
        const math::Vec3d d = p - c.location;
        return (d - c.direction * d.dot(c.direction)).length();
    }
    if (c.kind == CurveRecord::Kind::Circle) {
        const math::Vec3d d = p - c.location;
        const double h = d.dot(c.axis);
        const double rho = std::sqrt(std::max(0.0, d.length_sq() - h * h));
        return std::sqrt((rho - c.radius) * (rho - c.radius) + h * h);
    }
    if (c.kind == CurveRecord::Kind::BSpline) {
        const brep::BSpline3 spline(c.degree, c.knots, c.poles, c.weights);
        const double t = nearest_parameter(c, p, spline.domain_lo(), spline.domain_hi());
        return (c.evaluate(t) - p).length();
    }
    return std::numeric_limits<double>::infinity();
}

} // namespace

math::Vec3d CurveRecord::evaluate(double t) const {
    switch (kind) {
    case Kind::Line:
        return location + direction * t;
    case Kind::Circle:
        return location + x_dir * (radius * std::cos(t)) + axis.cross(x_dir) * (radius * std::sin(t));
    case Kind::Ellipse:
        return location + x_dir * (major_radius * std::cos(t)) +
               axis.cross(x_dir) * (minor_radius * std::sin(t));
    case Kind::BSpline: {
        const brep::BSpline3 spline(degree, knots, poles, weights);
        return spline.evaluate(t);
    }
    case Kind::None:
        break;
    }
    throw StepError("step: a curve without geometry cannot be evaluated");
}

// ---------------------------------------------------------------------------
// The reader
// ---------------------------------------------------------------------------

ReadResult read_body(std::string_view text) {
    Parser parser(text);
    const Document doc = parser.parse();
    const Graph g(doc);

    ReadResult result;
    for (const Part& h : doc.header)
        if (h.name == "FILE_SCHEMA" && !h.params.empty() && h.params[0].type == Value::Type::List &&
            !h.params[0].items.empty() && h.params[0].items[0].type == Value::Type::String)
            result.schema = h.params[0].items[0].text;
    if (result.schema.empty()) refuse("the header carries no FILE_SCHEMA");

    // The roots: the solid (one), and the shell-based surface models
    // that ride along (construction faces: listed, never taken into the body).
    std::vector<int> solid_shells;
    std::vector<int> model_shells;
    std::vector<int> solids;
    // The surface models a shape representation carries (the oracle
    // transfers the representations' items and nothing else: a model no
    // representation lists is an orphan, counted among the ignored).
    std::set<int> carried_models;
    for (const Entity& e : g.all()) {
        const Part* rep = Graph::part_suffix(e, "SHAPE_REPRESENTATION");
        if (rep == nullptr || rep->params.size() < 2) continue;
        for (const Value& v : list_param(*rep, e, 1))
            if (v.type == Value::Type::Ref) carried_models.insert(v.ref);
    }
    for (const Entity& e : g.all()) {
        const Part* p = Graph::geometric(e);
        if (p == nullptr) continue;
        if (p->name == "MANIFOLD_SOLID_BREP") {
            require_count(*p, e, 2);
            solids.push_back(e.id);
            solid_shells.push_back(ref_param(*p, e, 1));
        } else if (p->name == "BREP_WITH_VOIDS") {
            require_count(*p, e, 2);
            solids.push_back(e.id);
            solid_shells.push_back(ref_param(*p, e, 1));
            for (const Value& v : list_param(*p, e, 2))
                if (v.type == Value::Type::Ref) solid_shells.push_back(v.ref);
        } else if (p->name == "SHELL_BASED_SURFACE_MODEL") {
            if (carried_models.count(e.id) == 0) continue;  // an orphan model
            require_count(*p, e, 2);
            g.touch(e.id);
            for (const Value& v : list_param(*p, e, 1))
                if (v.type == Value::Type::Ref) model_shells.push_back(v.ref);
        }
    }
    if (solids.empty() && model_shells.empty())
        refuse("the DATA section carries no solid (MANIFOLD_SOLID_BREP) nor a shell-based model: assemblies and bare geometry are out of the S12 vocabulary");
    if (solids.size() > 1)
        refuse(std::to_string(solids.size()) + " solids: assemblies are out of the S12 vocabulary");

    // The length unit: the contexts of the representations that carry the
    // solid (or, without one, of every geometric context).
    const Unit unit = solids.empty() ? length_unit(g, model_shells) : length_unit(g, solids);
    result.units_declared = unit.name;
    result.units_factor_to_mm = unit.factor;
    result.angles_factor_to_rad = unit.angle;
    const double scale = unit.factor;

    // The faces, in the shells' order: the solid's first (they make the
    // body), then the surface models' (listed outside the body).
    std::vector<int> face_ids;
    std::map<int, bool> face_in_solid;
    auto take_shell = [&](int raw_shell, bool in_solid) {
        const int shell_id = unwrap(g, raw_shell);
        const Entity& sh = g.entity(shell_id);
        const Part* sp = Graph::geometric(sh);
        if (sp == nullptr || (sp->name != "CLOSED_SHELL" && sp->name != "OPEN_SHELL"))
            refuse("shell " + id_text(shell_id) + " is neither a CLOSED_SHELL nor an OPEN_SHELL");
        require_count(*sp, sh, 2);
        for (const Value& v : list_param(*sp, sh, 1)) {
            if (v.type != Value::Type::Ref) refuse("shell " + id_text(shell_id) + " lists a non-entity face");
            if (face_in_solid.emplace(v.ref, in_solid).second) {
                face_ids.push_back(v.ref);
            } else if (in_solid) {
                face_in_solid[v.ref] = true;
            }
        }
    };
    for (const int s : solid_shells) take_shell(s, true);
    for (const int s : model_shells) take_shell(s, solids.empty());

    // Vertices and edges are indexed by first encounter.
    std::map<int, int> vertex_index;
    std::map<int, int> edge_index;
    auto vertex_slot = [&](int vertex_id) -> int {
        const auto it = vertex_index.find(vertex_id);
        if (it != vertex_index.end()) return it->second;
        const Entity& ve = g.entity(vertex_id);
        const Part* vp = Graph::geometric(ve);
        if (vp == nullptr || vp->name != "VERTEX_POINT")
            refuse("vertex " + id_text(vertex_id) + " is not a VERTEX_POINT");
        const math::Vec3d p = read_point(g, ref_param(*vp, ve, 1), scale, "vertex " + id_text(vertex_id));
        const int index = static_cast<int>(result.points.size());
        result.points.push_back(p);
        vertex_index.emplace(vertex_id, index);
        return index;
    };

    for (const int face_id : face_ids) {
        const Entity& fe = g.entity(face_id);
        const Part* fp = Graph::geometric(fe);
        if (fp == nullptr || fp->name != "ADVANCED_FACE")
            refuse("face " + id_text(face_id) + " is not an ADVANCED_FACE");
        require_count(*fp, fe, 4);
        ReadFace face;
        face.same_sense = flag_param(*fp, fe, 3);
        const int surface_id = ref_param(*fp, fe, 2);
        face.surface = read_surface(g, surface_id, scale, unit.angle);
        const std::string who = "face " + id_text(face_id);

        bool loops_ok = true;
        for (const Value& bv : list_param(*fp, fe, 1)) {
            if (bv.type != Value::Type::Ref) {
                result.refusals.push_back(who + ": a bound is not an entity reference");
                loops_ok = false;
                continue;
            }
            const int bound_id = unwrap(g, bv.ref);
            const Entity& be = g.entity(bound_id);
            const Part* bp = Graph::geometric(be);
            if (bp == nullptr) {
                result.refusals.push_back(who + ": bound " + id_text(bound_id) + " is of an unknown kind");
                loops_ok = false;
                continue;
            }
            ReadLoop loop;
            bool bound_forward = true;
            if (bp->name == "FACE_OUTER_BOUND" || bp->name == "FACE_BOUND") {
                require_count(*bp, be, 3);
                loop.outer = bp->name == "FACE_OUTER_BOUND";
                bound_forward = flag_param(*bp, be, 2);
                const int loop_id = ref_param(*bp, be, 1);
                const Entity& le = g.entity(loop_id);
                const Part* lp = Graph::geometric(le);
                if (lp == nullptr || lp->name != "EDGE_LOOP") {
                    result.refusals.push_back(who + ": loop " + id_text(loop_id) + " is not an EDGE_LOOP (" +
                                              (lp != nullptr ? lp->name : std::string("a complex entity")) + ")");
                    loops_ok = false;
                    continue;
                }
                for (const Value& ov : list_param(*lp, le, 1)) {
                    if (ov.type != Value::Type::Ref) {
                        result.refusals.push_back(who + ": loop " + id_text(loop_id) + " lists a non-entity edge");
                        loops_ok = false;
                        continue;
                    }
                    const Entity& oe = g.entity(ov.ref);
                    const Part* op = Graph::geometric(oe);
                    if (op == nullptr || op->name != "ORIENTED_EDGE") {
                        result.refusals.push_back(who + ": loop " + id_text(loop_id) +
                                                  " lists something that is not an ORIENTED_EDGE");
                        loops_ok = false;
                        continue;
                    }
                    require_count(*op, oe, 5);
                    const int edge_id = ref_param(*op, oe, 3);
                    const bool orientation = flag_param(*op, oe, 4);
                    ReadCoEdge rc;
                    rc.forward = orientation;
                    auto it = edge_index.find(edge_id);
                    if (it == edge_index.end()) {
                        const Entity& ee = g.entity(edge_id);
                        const Part* ep = Graph::geometric(ee);
                        if (ep == nullptr || ep->name != "EDGE_CURVE")
                            refuse(who + ": edge " + id_text(edge_id) + " is not an EDGE_CURVE");
                        require_count(*ep, ee, 4);
                        ReadEdge edge;
                        edge.v0 = vertex_slot(ref_param(*ep, ee, 1));
                        edge.v1 = vertex_slot(ref_param(*ep, ee, 2));
                        const std::string edge_who = "edge " + id_text(edge_id);
                        if (ep->params.size() >= 5) edge.same_sense = flag_param(*ep, ee, 4);
                        const Value& cv = ep->params[3];
                        if (cv.type == Value::Type::Null || cv.type == Value::Type::Star) {
                            edge.degenerate = true;
                        } else if (cv.type == Value::Type::Ref) {
                            const CurveEntity ce = curve_entity(g, cv.ref, edge_who, 0);
                            edge.curve = read_curve(g, ce, scale, edge_who);
                            edge.v0_at_t0 = edge.same_sense == !ce.reversed;
                        } else {
                            refuse(edge_who + ": its curve parameter is neither a reference nor '$'");
                        }
                        if (edge.curve.kind == CurveRecord::Kind::None) {
                            if (edge.degenerate) {
                                // a pole edge: no curve by design
                            } else if (edge.v0 == edge.v1) {
                                edge.refusal = edge_who + ": its curve (" + edge.curve.entity +
                                               ") is not in the kernel vocabulary";
                                result.refusals.push_back(edge.refusal);
                            } else {
                                edge.refusal = edge_who + ": curve " + id_text(cv.ref) + " (" +
                                               edge.curve.entity + ") is not in the kernel vocabulary";
                                result.refusals.push_back(edge.refusal);
                            }
                        }
                        it = edge_index.emplace(edge_id, static_cast<int>(result.edges.size())).first;
                        result.edges.push_back(std::move(edge));
                    }
                    rc.edge = it->second;
                    loop.coedges.push_back(rc);
                }
            } else if (bp->name == "VERTEX_LOOP") {
                require_count(*bp, be, 2);
                vertex_slot(ref_param(*bp, be, 1));
                loop.outer = true;
            } else {
                result.refusals.push_back(who + ": bound " + id_text(bound_id) + " is a " + bp->name +
                                          ", not in the vocabulary");
                loops_ok = false;
                continue;
            }
            if (!bound_forward)
                for (ReadCoEdge& rc : loop.coedges) rc.forward = !rc.forward;
            face.loops.push_back(std::move(loop));
        }
        if (face.loops.empty()) {
            result.refusals.push_back(who + ": the face has no loop");
            loops_ok = false;
        }

        const bool in_solid = face_in_solid[face_id];
        if (face.surface.kind == SurfaceRecord::Kind::NotKernel) {
            face.refusal = who + ": surface " + id_text(surface_id) + " (" + face.surface.entity +
                           ") is not in the kernel vocabulary";
        } else if (!in_solid) {
            face.refusal = who + ": outside the solid (a shell-based surface model's face): listed, not taken into the body";
        } else if (!loops_ok) {
            face.refusal = who + ": its loops could not be read (see the refusals above)";
        } else {
            face.built = true;  // placed below, once the edges' ranges are known
        }
        if (!face.built) result.refusals.push_back(face.refusal);
        result.faces.push_back(std::move(face));
    }

    // The parameter ranges: the curve's own direction decides which
    // vertex starts the arc.
    for (ReadEdge& edge : result.edges) {
        if (edge.curve.kind == CurveRecord::Kind::None) continue;
        const int s = edge.v0_at_t0 ? edge.v0 : edge.v1;
        const int e = edge.v0_at_t0 ? edge.v1 : edge.v0;
        set_parameter_range(edge.curve, result.points[static_cast<std::size_t>(s)],
                            result.points[static_cast<std::size_t>(e)]);
    }

    // Every face takes its surface's class, at the placement its edges
    // reach (the kernel's cylinders and cone are finite).
    for (ReadFace& face : result.faces) {
        if (!face.built) continue;
        AxialExtent extent;
        if (face.surface.kind == SurfaceRecord::Kind::Cylinder || face.surface.kind == SurfaceRecord::Kind::Cone) {
            for (const ReadLoop& loop : face.loops)
                for (const ReadCoEdge& rc : loop.coedges) {
                    const ReadEdge& edge = result.edges[static_cast<std::size_t>(rc.edge)];
                    if (edge.curve.kind == CurveRecord::Kind::None) continue;
                    for (int k = 0; k <= 64; ++k) {
                        const double t =
                            edge.curve.t0 + (edge.curve.t1 - edge.curve.t0) * static_cast<double>(k) / 64.0;
                        extent.add((edge.curve.evaluate(t) - face.surface.origin).dot(face.surface.axis));
                    }
                }
        }
        std::string gap;
        face.placed = place_surface(face.surface, extent, gap);
        if (face.placed == nullptr) {
            face.built = false;
            face.refusal = "face (" + face.surface.entity + "): " + gap;
            result.refusals.push_back(face.refusal);
        }
    }

    result.ignored_entities = g.total() - g.touched();

    // The body: one shell, the built faces, every edge, every vertex.
    auto body = std::make_unique<brep::BRepBody>();
    for (const math::Vec3d& p : result.points) {
        brep::Vertex v(p);
        v.set_id(static_cast<brep::VertexId>(body->vertices.size()));
        body->vertices.push_back(v);
    }
    for (const ReadEdge& edge : result.edges) {
        brep::Edge e(static_cast<brep::VertexId>(std::max(edge.v0, 0)),
                     static_cast<brep::VertexId>(std::max(edge.v1, 0)));
        e.set_id(static_cast<brep::EdgeId>(body->edges.size()));
        body->edges.push_back(e);
    }
    brep::Shell shell;
    for (const ReadFace& face : result.faces) {
        if (!face.built) continue;
        brep::Face f(face.placed);
        f.set_id(static_cast<brep::FaceId>(shell.faces().size()));
        f.set_forward(face.same_sense);
        for (const ReadLoop& loop : face.loops) {
            brep::Loop l;
            l.set_outer(loop.outer);
            for (const ReadCoEdge& rc : loop.coedges)
                l.add_coedge(brep::CoEdge(static_cast<brep::EdgeId>(rc.edge), !rc.forward));
            f.add_loop(std::move(l));
        }
        shell.add_face(std::move(f));
    }
    shell.set_closed(!solid_shells.empty());
    body->solid.set_shell(std::move(shell));
    if (!body->solid.shell().faces().empty()) brep::link_radial_edges(*body);
    result.body = std::move(body);
    return result;
}

// ---------------------------------------------------------------------------
// The writer
// ---------------------------------------------------------------------------

std::string write_body(const brep::BRepBody& body, const std::map<brep::EdgeId, CurveRecord>& explicit_curves,
                       const WriteOptions& options) {
    const std::vector<brep::Face>& faces = body.solid.shell().faces();
    if (faces.empty()) refuse("write: the body has no face");
    for (const brep::Edge& edge : body.edges) {
        if (edge.vertex(0) >= body.vertices.size() || edge.vertex(1) >= body.vertices.size())
            refuse("write: edge " + std::to_string(edge.id()) + " refers to a vertex the body does not carry");
    }
    const std::string name = options.part_name.empty() ? std::string("body") : options.part_name;
    for (const char ch : name)
        if (static_cast<unsigned char>(ch) < 0x20 || static_cast<unsigned char>(ch) > 0x7E)
            refuse("write: the part name carries a character outside printable ASCII");

    Emitter e;
    // The PDM chain of AP203 (CONFIG_CONTROL_DESIGN), the oracle's
    // own minimal shape.
    const int app_ctx = e.add("APPLICATION_CONTEXT('core data for automotive mechanical design processes')");
    e.add("APPLICATION_PROTOCOL_DEFINITION('international standard','config_control_design',1994," + id_text(app_ctx) +
          ")");
    const int product_context = e.add("PRODUCT_CONTEXT(''," + id_text(app_ctx) + ",'mechanical')");
    const int product = e.add("PRODUCT('" + name + "','" + name + "','',(" + id_text(product_context) + "))");
    const int formation = e.add("PRODUCT_DEFINITION_FORMATION('',''," + id_text(product) + ")");
    const int pd_context = e.add("PRODUCT_DEFINITION_CONTEXT('part definition'," + id_text(app_ctx) + ",'design')");
    const int definition = e.add("PRODUCT_DEFINITION('design',''," + id_text(formation) + "," +
                                 id_text(pd_context) + ")");
    const int pd_shape = e.add("PRODUCT_DEFINITION_SHAPE('',''," + id_text(definition) + ")");
    const int length_unit = e.add("( LENGTH_UNIT() NAMED_UNIT(*) SI_UNIT(.MILLI.,.METRE.) )");
    const int angle_unit = e.add("( NAMED_UNIT(*) PLANE_ANGLE_UNIT() SI_UNIT($,.RADIAN.) )");
    const int solid_angle_unit = e.add("( NAMED_UNIT(*) SI_UNIT($,.STERADIAN.) SOLID_ANGLE_UNIT() )");
    const int uncertainty = e.add("UNCERTAINTY_MEASURE_WITH_UNIT(LENGTH_MEASURE(1.E-07)," + id_text(length_unit) +
                                  ",'distance_accuracy_value','the kernel''s decision tolerance')");
    const int context = e.add("( GEOMETRIC_REPRESENTATION_CONTEXT(3) GLOBAL_UNCERTAINTY_ASSIGNED_CONTEXT((" +
                              id_text(uncertainty) + ")) GLOBAL_UNIT_ASSIGNED_CONTEXT((" + id_text(length_unit) + "," +
                              id_text(angle_unit) + "," + id_text(solid_angle_unit) +
                              ")) REPRESENTATION_CONTEXT('','') )");
    e.add("PRODUCT_RELATED_PRODUCT_CATEGORY('part',$,(" + id_text(product) + "))");

    // The geometry: faces in shell order, loops in order, edges and
    // vertices in first-encounter order.
    std::map<brep::VertexId, int> vertex_ids;
    std::map<brep::EdgeId, int> edge_ids;
    std::map<brep::EdgeId, CurveRecord> derived;  // the curves derived from p-curves, for the cross-check
    auto vertex_entity = [&](brep::VertexId vid) -> int {
        const auto it = vertex_ids.find(vid);
        if (it != vertex_ids.end()) return it->second;
        const int p = emit_point(e, body.vertices[vid].position());
        const int v = e.add("VERTEX_POINT(''," + id_text(p) + ")");
        vertex_ids.emplace(vid, v);
        return v;
    };
    // The edge's 3D curve derived from a coedge's p-curve, in the
    // coedge's traversal order.
    auto curve_along = [&](const brep::CoEdge& ce, const brep::Face& f, const brep::Edge& edge,
                           CurveRecord& c) -> bool {
        const brep::PCurve* pc = ce.p_curve();
        const brep::SurfaceGeometry* surface = f.surface();
        if (pc == nullptr || surface == nullptr)
            refuse("write: edge " + std::to_string(edge.id()) + ": its coedge carries no p-curve on face " +
                   std::to_string(f.id()) + " (the faceted world): the vocabulary derives 3D curves from p-curves");
        const std::vector<math::Vec3d> pts = sample_pcurve(*pc, *surface, 16);
        CurveRecord found;
        if (!conic_through(pts, found))
            refuse("write: edge " + std::to_string(edge.id()) + ": its p-curve maps to neither a line nor a circle on face " +
                   std::to_string(f.id()) + ": supply the edge's curve explicitly");
        // The derived curve starts where the coedge starts.
        const math::Vec3d start = body.vertices[ce.start_vertex(body.edges)].position();
        const math::Vec3d end = body.vertices[ce.end_vertex(body.edges)].position();
        const double d0 = (pts.front() - start).length();
        const double d1 = (pts.back() - end).length();
        if (!(d0 <= kExactBand) || !(d1 <= kExactBand))
            refuse("write: edge " + std::to_string(edge.id()) + ": the derived curve misses its vertices by up to " +
                   fixed(std::max(d0, d1)) + " mm");
        c = found;
        return true;
    };

    std::vector<int> face_entities;
    for (const brep::Face& f : faces) {
        const brep::SurfaceGeometry* surface = f.surface();
        if (surface == nullptr) refuse("write: face " + std::to_string(f.id()) + " has no surface (the faceted world)");
        SurfaceWriter sw;
        surface->accept(sw);
        if (!sw.o.refusal.empty()) refuse("write: face " + std::to_string(f.id()) + ": " + sw.o.refusal);
        const int surface_id = emit_surface(e, sw.o);

        std::vector<int> bounds;
        if (f.loops().empty()) refuse("write: face " + std::to_string(f.id()) + " has no loop");
        for (const brep::Loop& loop : f.loops()) {
            std::vector<int> oriented;
            for (const brep::CoEdge& ce : loop.coedges()) {
                if (ce.edge() >= body.edges.size())
                    refuse("write: face " + std::to_string(f.id()) + " uses edge " + std::to_string(ce.edge()) +
                           ", which the body does not carry");
                const brep::Edge& edge = body.edges[ce.edge()];
                auto it = edge_ids.find(ce.edge());
                if (it == edge_ids.end()) {
                    CurveRecord curve;
                    bool same_sense = true;
                    const auto explicit_it = explicit_curves.find(ce.edge());
                    if (explicit_it != explicit_curves.end()) {
                        curve = explicit_it->second;
                    } else {
                        curve_along(ce, f, edge, curve);
                        same_sense = !ce.reversed();
                        derived.emplace(ce.edge(), curve);
                    }
                    if (curve.kind == CurveRecord::Kind::None)
                        refuse("write: edge " + std::to_string(ce.edge()) + ": the explicit curve has no geometry");
                    const int v0 = vertex_entity(edge.vertex(0));
                    const int v1 = vertex_entity(edge.vertex(1));
                    const int curve_id = emit_curve(e, curve, edge.id());
                    const int ec = e.add("EDGE_CURVE(''," + id_text(v0) + "," + id_text(v1) + "," + id_text(curve_id) +
                                         ",." + (same_sense ? "T" : "F") + ".)");
                    it = edge_ids.emplace(ce.edge(), ec).first;
                } else {
                    // The other coedge's derivation must agree with the first's.
                    const auto d = derived.find(ce.edge());
                    if (d != derived.end()) {
                        const brep::PCurve* pc = ce.p_curve();
                        if (pc == nullptr || f.surface() == nullptr)
                            refuse("write: edge " + std::to_string(ce.edge()) + ": its coedge on face " +
                                   std::to_string(f.id()) + " carries no p-curve (the faceted world)");
                        double worst = 0.0;
                        for (const math::Vec3d& q : sample_pcurve(*pc, *f.surface(), 16))
                            worst = std::max(worst, distance_to_curve(d->second, q));
                        if (!(worst <= kExactBand))
                            refuse("write: edge " + std::to_string(ce.edge()) + ": its two coedges derive different 3D curves (apart by up to " +
                                   fixed(worst) + " mm)");
                    }
                }
                oriented.push_back(e.add("ORIENTED_EDGE('',*,*," + id_text(it->second) + ",." +
                                         (ce.reversed() ? "F" : "T") + ".)"));
            }
            const int loop_id = e.add("EDGE_LOOP(''," + list_of(oriented) + ")");
            bounds.push_back(e.add(std::string(loop.is_outer() ? "FACE_OUTER_BOUND" : "FACE_BOUND") + "(''," +
                                   id_text(loop_id) + ",.T.)"));
        }
        face_entities.push_back(e.add("ADVANCED_FACE(''," + list_of(bounds) + "," + id_text(surface_id) + ",." +
                                             (f.forward() ? "T" : "F") + ".)"));
    }
    const int shell = e.add("CLOSED_SHELL(''," + list_of(face_entities) + ")");
    const int origin = emit_point(e, {0.0, 0.0, 0.0});
    const int axis = emit_direction(e, {0.0, 0.0, 1.0});
    const int ref = emit_direction(e, {1.0, 0.0, 0.0});
    const int placement = e.add("AXIS2_PLACEMENT_3D(''," + id_text(origin) + "," + id_text(axis) + "," +
                                id_text(ref) + ")");
    const int solid = e.add("MANIFOLD_SOLID_BREP('" + name + "'," + id_text(shell) + ")");
    const int representation = e.add("SHAPE_REPRESENTATION('',(" + id_text(placement) + "," + id_text(solid) + ")," +
                                     id_text(context) + ")");
    e.add("SHAPE_DEFINITION_REPRESENTATION(" + id_text(pd_shape) + "," + id_text(representation) + ")");

    std::string out = "ISO-10303-21;\nHEADER;\n";
    out += "FILE_DESCRIPTION(('CAD_zero kernel body'),'2;1');\n";
    out += "FILE_NAME('" + name + ".step','1970-01-01T00:00:00',('CAD_zero'),('CAD_zero'),'CAD_zero io','CAD_zero','');\n";
    out += "FILE_SCHEMA(('CONFIG_CONTROL_DESIGN'));\nENDSEC;\nDATA;\n";
    out += e.serialize();
    out += "ENDSEC;\nEND-ISO-10303-21;\n";
    return out;
}

} // namespace CAD_0::io::step
