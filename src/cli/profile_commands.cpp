#include <cmath>
#include <string>

#include "commands.hpp"
#include "spanwright/clearance.hpp"
#include "spanwright/cli.hpp"
#include "spanwright/clipping.hpp"
#include "spanwright/drawing.hpp"
#include "spanwright/error.hpp"
#include "spanwright/pulling.hpp"
#include "spanwright/reels.hpp"
#include "spanwright/shield.hpp"
#include "spanwright/structures.hpp"
#include "spanwright/text.hpp"
#include "spanwright/unbalanced.hpp"
#include "spanwright/units.hpp"

namespace sw::cli {
using units::figure;
using units::Kind;
using units::show;
using units::unit_of;

int clearance_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    return each_section(args, io, as_json, [&](const Line& line) -> int {
        SagTension st = sag_tension(line);
        std::vector<Lowest> low = clearances(line, st);
        double needed = line.ground_clearance;
        std::size_t least = 0;
        bool short_of = false;
        for (std::size_t i = 0; i < low.size(); ++i) {
            if (low[i].clearance() < low[least].clearance()) {
                least = i;
            }
            short_of = short_of || (needed > 0 && low[i].clearance() < needed);
        }
        std::vector<CrossingCheck> over = crossings(line, st);
        for (const CrossingCheck& c : over) {
            short_of = short_of || !c.enough();
        }
        std::vector<ObjectCheck> beside = objects(line, st);
        for (const ObjectCheck& o : beside) {
            short_of = short_of || !o.enough();
        }
        if (as_json) {
            json::Value crossed = json::Value::array();
            for (const CrossingCheck& c : over) {
                crossed.add(json::Value::object()
                                .put("crossing", c.crossing.name)
                                .put("case", c.lowest.weather)
                                .put("chainage_m", c.lowest.chainage)
                                .put("conductor_m", c.lowest.conductor)
                                .put("surface_m", c.lowest.ground)
                                .put("clearance_m", c.lowest.clearance())
                                .put("needed_m", c.crossing.clearance)
                                .put("enough", c.enough()));
            }
            json::Value spans = json::Value::array();
            for (const Lowest& l : low) {
                spans.add(json::Value::object()
                              .put("span", span_name(line, l.span))
                              .put("case", l.weather)
                              .put("chainage_m", l.chainage)
                              .put("conductor_m", l.conductor)
                              .put("ground_m", l.ground)
                              .put("clearance_m", l.clearance())
                              .put("enough", needed <= 0 || l.clearance() >= needed));
            }
            json::Value doc = document("clearance");
            doc.put("line", line.name)
                .put("needed_m", needed)
                .put("spans", spans)
                .put("crossings", crossed);
            io.out << doc.str();
            return short_of ? findings : ok;
        }
        io.out << line.name
               << ": the lowest the conductor comes to the ground in each span, final\n";
        if (needed > 0) {
            io.out << "it must keep " << show(needed, Kind::length) << " clear\n";
        }
        text::Table t({"span", "case", heading("at", Kind::length),
                       heading("conductor", Kind::length), heading("ground", Kind::length),
                       heading("clearance", Kind::length), ""});
        for (const Lowest& l : low) {
            t.row({span_name(line, l.span), l.weather, figure(l.chainage, Kind::length),
                   figure(l.conductor, Kind::length), figure(l.ground, Kind::length),
                   figure(l.clearance(), Kind::length),
                   needed > 0 && l.clearance() < needed ? "short" : ""});
        }
        const Lowest& w = low[least];
        io.out << "\n"
               << t.str() << "\nthe least is " << show(w.clearance(), Kind::length) << " in span "
               << span_name(line, w.span) << " under " << w.weather;
        if (needed > 0) {
            double margin = w.clearance() - needed;
            io.out << ", " << show(std::abs(margin), Kind::length)
                   << (margin >= 0 ? " more than needed" : " less than needed");
        }
        io.out << "\n";
        if (!beside.empty()) {
            text::Table b({"object", "case", heading("blown out", Kind::length),
                           heading("conductor", Kind::length), heading("distance", Kind::length),
                           heading("needed", Kind::length), ""});
            for (const ObjectCheck& o : beside) {
                b.row({o.object.name, o.nearest.weather, figure(o.nearest.blown, Kind::length),
                       figure(o.nearest.elevation, Kind::length),
                       figure(o.nearest.distance, Kind::length),
                       figure(o.object.clearance, Kind::length), o.enough() ? "" : "short"});
            }
            io.out << "\n" << b.str();
        }
        if (over.empty()) {
            return short_of ? findings : ok;
        }
        text::Table x({"crossing", "case", heading("at", Kind::length),
                       heading("conductor", Kind::length), heading("surface", Kind::length),
                       heading("clearance", Kind::length), heading("needed", Kind::length), ""});
        for (const CrossingCheck& c : over) {
            x.row({c.crossing.name, c.lowest.weather, figure(c.lowest.chainage, Kind::length),
                   figure(c.lowest.conductor, Kind::length), figure(c.lowest.ground, Kind::length),
                   figure(c.lowest.clearance(), Kind::length),
                   figure(c.crossing.clearance, Kind::length), c.enough() ? "" : "short"});
        }
        io.out << "\n" << x.str();
        return short_of ? findings : ok;
    });
}

/// Every structure's supports in every case, final, as JSON.
json::Value supports_json(const Line& line, const SagTension& st,
                          const std::vector<std::vector<Support>>& each) {
    json::Value structures = json::Value::array();
    for (std::size_t j = 0; j < line.structures.size(); ++j) {
        const Structure& s = line.structures[j];
        json::Value cases = json::Value::array();
        for (std::size_t k = 0; k < st.cases.size(); ++k) {
            const Support& x = each[k][j];
            json::Value c = json::Value::object();
            c.put("case", st.cases[k].weather.name)
                .put("weight_span_m", x.weight_span)
                .put("vertical_n", x.vertical)
                .put("transverse_n", x.transverse)
                .put("uplift", x.uplift());
            if (s.hold == Hold::suspension) {
                c.put("swing_rad", x.swing);
            }
            cases.add(c);
        }
        structures.add(json::Value::object()
                           .put("name", s.name)
                           .put("hold", s.hold == Hold::dead_end ? "dead end" : "suspension")
                           .put("chainage_m", s.chainage)
                           .put("turn_rad", s.angle)
                           .put("wind_span_m", each.front()[j].wind_span)
                           .put("cases", cases));
    }
    return structures;
}

int structures_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    bool csv = args.flag("csv");
    if (csv && as_json) {
        throw UsageError("give --csv or --json, not both");
    }
    return each_section(args, io, as_json || csv, [&](const Line& line) -> int {
        if (line.structures.empty()) {
            throw InputError("the line gives its spans but no structures");
        }
        SagTension st = sag_tension(line);
        std::vector<std::vector<Support>> each;
        for (const Case& c : st.cases) {
            each.push_back(supports(line, c, Stage::final));
        }
        if (csv) {
            io.out << "structure,hold,chainage " << unit_of(Kind::length) << ",wind span "
                   << unit_of(Kind::length);
            for (const Case& c : st.cases) {
                io.out << "," << c.weather.name << " weight span " << unit_of(Kind::length);
            }
            io.out << "\n";
            for (std::size_t j = 0; j < line.structures.size(); ++j) {
                const Structure& s = line.structures[j];
                io.out << s.name << "," << (s.hold == Hold::dead_end ? "dead end" : "suspension")
                       << "," << figure(s.chainage, Kind::length) << ","
                       << figure(each.front()[j].wind_span, Kind::length);
                for (std::size_t k = 0; k < st.cases.size(); ++k) {
                    io.out << "," << figure(each[k][j].weight_span, Kind::length);
                }
                io.out << "\n";
            }
            return ok;
        }
        if (as_json) {
            bool lifted = false;
            for (const auto& row : each) {
                for (const Support& x : row) {
                    lifted = lifted || x.uplift();
                }
            }
            json::Value doc = document("structures");
            doc.put("line", line.name).put("structures", supports_json(line, st, each));
            io.out << doc.str();
            return lifted ? findings : ok;
        }
        std::vector<std::string> head{"structure", "hold", heading("at", Kind::length),
                                      heading("wind span", Kind::length)};
        for (const Case& c : st.cases) {
            head.push_back(c.weather.name);
        }
        text::Table t(head);
        std::vector<std::string> lifted;
        for (std::size_t j = 0; j < line.structures.size(); ++j) {
            const Structure& s = line.structures[j];
            std::vector<std::string> row{
                s.name, s.hold == Hold::dead_end ? "dead end" : "suspension",
                figure(s.chainage, Kind::length), figure(each.front()[j].wind_span, Kind::length)};
            for (std::size_t k = 0; k < st.cases.size(); ++k) {
                row.push_back(figure(each[k][j].weight_span, Kind::length));
                if (each[k][j].uplift()) {
                    lifted.push_back(s.name + " under " + st.cases[k].weather.name);
                }
            }
            t.row(row);
        }
        io.out << line.name
               << ": the wind span and each case's weight span at every structure, final\n\n"
               << t.str();
        if (lifted.empty()) {
            io.out << "\nthe conductor hangs from every structure in every case\n";
            return ok;
        }
        io.out << "\nuplift: the conductor pulls up";
        for (std::size_t i = 0; i < lifted.size(); ++i) {
            io.out << (i == 0 ? " " : ", ") << lifted[i];
        }
        io.out << "\n";
        return findings;
    });
}

int loads_command(Args& args, Streams& io) {
    auto name = args.option("case");
    bool as_json = args.flag("json");
    return each_section(args, io, as_json, [&](const Line& line) -> int {
        if (line.structures.empty()) {
            throw InputError("the line gives its spans but no structures");
        }
        SagTension st = sag_tension(line);
        // the case that loads the conductor most, unless one is named
        const Case* c = &st.cases.front();
        if (name) {
            c = &st.find(text::lower(*name));
        } else {
            for (const Case& k : st.cases) {
                if (k.load.resultant > c->load.resultant) {
                    c = &k;
                }
            }
        }
        LoadFactors f{line.load_factors[0], line.load_factors[1], line.load_factors[2]};
        std::vector<StructureLoad> loads = structure_loads(line, *c, f);
        if (as_json) {
            json::Value list = json::Value::array();
            for (const StructureLoad& l : loads) {
                list.add(json::Value::object()
                             .put("structure", line.structures[l.structure].name)
                             .put("vertical_n", l.vertical)
                             .put("transverse_n", l.transverse)
                             .put("longitudinal_n", l.longitudinal));
            }
            json::Value doc = document("loads");
            doc.put("line", line.name)
                .put("case", c->weather.name)
                .put("vertical_factor", f.vertical)
                .put("wind_factor", f.wind)
                .put("tension_factor", f.tension)
                .put("structures", list);
            io.out << doc.str();
            return ok;
        }
        io.out << line.name << ": factored loads from one conductor under " << c->weather.name
               << ", final\n"
               << "factors " << text::fixed(f.vertical, 2) << " on the weight, "
               << text::fixed(f.wind, 2) << " on the wind and " << text::fixed(f.tension, 2)
               << " on the tension\n\n";
        text::Table t({"structure", "hold", heading("vertical", Kind::force),
                       heading("transverse", Kind::force), heading("longitudinal", Kind::force)});
        for (const StructureLoad& l : loads) {
            const Structure& s = line.structures[l.structure];
            t.row({s.name, s.hold == Hold::dead_end ? "dead end" : "suspension",
                   figure(l.vertical, Kind::force), figure(l.transverse, Kind::force),
                   figure(l.longitudinal, Kind::force)});
        }
        io.out << t.str();
        return ok;
    });
}

int swing_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    return each_section(args, io, as_json, [&](const Line& line) -> int {
        if (line.structures.empty()) {
            throw InputError("the line gives its spans but no structures");
        }
        SagTension st = sag_tension(line);
        std::vector<std::vector<Support>> each;
        for (const Case& c : st.cases) {
            each.push_back(supports(line, c, Stage::final));
        }
        if (as_json) {
            bool past = false;
            for (std::size_t j = 0; j < line.structures.size(); ++j) {
                for (const auto& row : each) {
                    past = past || (line.swing_limit > 0 && row[j].swing > line.swing_limit);
                }
            }
            json::Value doc = document("swing");
            doc.put("line", line.name)
                .put("limit_rad", line.swing_limit)
                .put("structures", supports_json(line, st, each));
            io.out << doc.str();
            return past ? findings : ok;
        }
        std::vector<std::string> head{"structure", heading("turn", Kind::angle)};
        for (const Case& c : st.cases) {
            head.push_back(c.weather.name);
        }
        text::Table t(head);
        double worst = 0;
        std::string where;
        std::vector<std::string> over;
        for (std::size_t j = 0; j < line.structures.size(); ++j) {
            const Structure& s = line.structures[j];
            if (s.hold != Hold::suspension) {
                continue;
            }
            std::vector<std::string> row{s.name, figure(s.angle, Kind::angle)};
            for (std::size_t k = 0; k < st.cases.size(); ++k) {
                double a = each[k][j].swing;
                row.push_back(figure(a, Kind::angle));
                if (a > worst) {
                    worst = a;
                    where = s.name + " under " + st.cases[k].weather.name;
                }
                if (line.swing_limit > 0 && a > line.swing_limit) {
                    over.push_back(s.name + " under " + st.cases[k].weather.name);
                }
            }
            t.row(row);
        }
        if (t.str().find('\n') == t.str().size() - 1) {
            io.out << line.name << ": no suspension structures to swing between "
                   << line.structures.front().name << " and " << line.structures.back().name
                   << "\n";
            return ok;
        }
        io.out << line.name << ": how far each suspension insulator swings, in degrees, final\n";
        if (line.swing_limit > 0) {
            io.out << "it may swing " << show(line.swing_limit, Kind::angle) << "\n";
        }
        io.out << "\n"
               << t.str() << "\nthe most is " << show(worst, Kind::angle) << ", at " << where
               << "\n";
        if (over.empty()) {
            return ok;
        }
        io.out << "past the limit:";
        for (std::size_t i = 0; i < over.size(); ++i) {
            io.out << (i == 0 ? " " : ", ") << over[i];
        }
        io.out << "\n";
        return findings;
    });
}

int clipping_command(Args& args, Streams& io) {
    auto at = args.quantity("temperature", Kind::temperature);
    bool as_json = args.flag("json");
    Line line = load_line(args);
    if (line.structures.empty()) {
        throw InputError("the line gives its spans but no structures");
    }
    SagTension st = sag_tension(line);
    double t = at.value_or(line.stringing.temperature);
    InBlocks blocks = in_blocks(line, st, t);
    std::vector<Offset> offsets = clipping_offsets(line, st, t);
    if (as_json) {
        json::Value spans = json::Value::array();
        for (std::size_t i = 0; i < line.spans.size(); ++i) {
            spans.add(json::Value::object()
                          .put("span", span_name(line, i))
                          .put("in_blocks_n", blocks.horizontal[i]));
        }
        json::Value moves = json::Value::array();
        for (const Offset& o : offsets) {
            moves.add(json::Value::object()
                          .put("structure", line.structures[o.structure].name)
                          .put("offset_m", o.shift));
        }
        json::Value doc = document("clipping");
        doc.put("line", line.name)
            .put("temperature_c", t)
            .put("clipped_n", st.initial.horizontal(line.conductor.weight(), t))
            .put("spans", spans)
            .put("offsets", moves);
        io.out << doc.str();
        return ok;
    }
    io.out << line.name << ": sagged in blocks at " << show(t, Kind::temperature)
           << ", then clipped in at "
           << show(st.initial.horizontal(line.conductor.weight(), t), Kind::force) << "\n\n";
    text::Table spans({"span", heading("in blocks", Kind::force)});
    for (std::size_t i = 0; i < line.spans.size(); ++i) {
        spans.row({span_name(line, i), figure(blocks.horizontal[i], Kind::force)});
    }
    io.out << spans.str() << "\n";
    text::Table t2({"structure", "offset " + thin_unit(), "toward"});
    for (const Offset& o : offsets) {
        const std::string& ahead = line.structures[o.structure + 1].name;
        const std::string& behind = line.structures[o.structure - 1].name;
        t2.row({line.structures[o.structure].name, thin(std::abs(o.shift)),
                std::abs(o.shift) < 5e-4 ? "" : (o.shift > 0 ? behind : ahead)});
    }
    io.out << t2.str()
           << "\nmove the clamp along the conductor from its mark toward the structure named, by "
              "the offset\n";
    return ok;
}

int pull_command(Args& args, Streams& io) {
    auto held = args.quantity("tension", Kind::force);
    double friction = 0.015;
    if (auto f = args.option("friction")) {
        std::string v(text::trim(*f));
        bool percent = !v.empty() && v.back() == '%';
        auto n = text::number(percent ? v.substr(0, v.size() - 1) : v);
        if (!n) {
            throw UsageError("--friction is a share of the tension, as 1.5%");
        }
        friction = percent ? *n / 100 : *n;
    }
    bool back = args.flag("back");
    bool as_json = args.flag("json");
    Line line = load_line(args);
    if (line.structures.empty()) {
        throw InputError("the line gives its spans but no structures");
    }
    double tensioner = held.value_or(line.stringing.horizontal);
    if (!(tensioner > 0)) {
        throw UsageError("give the --tension the tensioner holds back");
    }
    Pull p = pull(line, tensioner, friction, back ? Direction::back : Direction::forward);
    if (as_json) {
        json::Value blocks = json::Value::array();
        for (const BlockTension& b : p.blocks) {
            blocks.add(json::Value::object()
                           .put("structure", line.structures[b.structure].name)
                           .put("in_n", b.in)
                           .put("out_n", b.out));
        }
        json::Value doc = document("pull");
        doc.put("line", line.name)
            .put("direction", back ? "back" : "forward")
            .put("friction", friction)
            .put("tensioner_n", p.tensioner)
            .put("blocks", blocks)
            .put("puller_n", p.puller)
            .put("greatest_n", p.greatest());
        io.out << doc.str();
        return ok;
    }
    const Structure& first = back ? line.structures.back() : line.structures.front();
    const Structure& last = back ? line.structures.front() : line.structures.back();
    io.out << line.name << ": " << line.conductor.title() << " pulled from " << first.name << " to "
           << last.name << ", each block taking " << text::fixed(friction * 100, 1) << "%\n\n";
    text::Table t({"block", heading("in", Kind::force), heading("out", Kind::force)});
    for (const BlockTension& b : p.blocks) {
        t.row({line.structures[b.structure].name, figure(b.in, Kind::force),
               figure(b.out, Kind::force)});
    }
    io.out << "the tensioner at " << first.name << " holds " << show(p.tensioner, Kind::force)
           << "\n\n"
           << t.str() << "\nthe puller at " << last.name << " pulls " << show(p.puller, Kind::force)
           << "; the most anywhere is " << show(p.greatest(), Kind::force) << ", "
           << text::fixed(100 * p.greatest() / line.conductor.strength, 1)
           << "% of the rated strength\n";
    return ok;
}

int reels_command(Args& args, Streams& io) {
    ReelRules rules;
    auto reel = args.quantity("reel", Kind::length);
    rules.tail = args.quantity("tail", Kind::length).value_or(rules.tail);
    rules.clear = args.quantity("clear", Kind::length).value_or(rules.clear);
    bool as_json = args.flag("json");
    Line line = load_line(args);
    if (!reel) {
        throw UsageError("give the length of conductor on a --reel");
    }
    if (line.structures.empty()) {
        throw InputError("the line gives its spans but no structures");
    }
    rules.reel = *reel;
    SagTension st = sag_tension(line);
    ReelPlan plan = plan_reels(line, st, rules);
    if (as_json) {
        json::Value reels = json::Value::array();
        for (std::size_t i = 0; i < plan.reels.size(); ++i) {
            json::Value r = json::Value::object();
            r.put("used_m", plan.reels[i].used).put("left_m", plan.reels[i].left);
            if (i < plan.splices.size()) {
                r.put("spliced_in", span_name(line, plan.splices[i].span))
                    .put("along_m", plan.splices[i].along);
            }
            reels.add(r);
        }
        json::Value doc = document("reels");
        doc.put("line", line.name)
            .put("reel_m", rules.reel)
            .put("needed_m", plan.needed)
            .put("reels", reels);
        io.out << doc.str();
        return ok;
    }
    io.out << line.name << ": " << show(plan.needed, Kind::length) << " of "
           << line.conductor.title() << " for each phase, " << show(rules.tail, Kind::length)
           << " tails included, on reels of " << show(rules.reel, Kind::length) << "\n\n";
    text::Table t({"reel", heading("used", Kind::length), heading("left", Kind::length),
                   "spliced in", heading("along it", Kind::length)});
    for (std::size_t i = 0; i < plan.reels.size(); ++i) {
        bool spliced = i < plan.splices.size();
        const Splice* s = spliced ? &plan.splices[i] : nullptr;
        t.row({std::to_string(i + 1), figure(plan.reels[i].used, Kind::length),
               figure(plan.reels[i].left, Kind::length), s ? span_name(line, s->span) : "",
               s ? figure(s->along, Kind::length) : ""});
    }
    double waste = 0;
    for (const Reel& r : plan.reels) {
        waste += r.left;
    }
    io.out << t.str() << "\n"
           << plan.reels.size() << (plan.reels.size() == 1 ? " reel" : " reels") << " and "
           << plan.splices.size() << (plan.splices.size() == 1 ? " splice" : " splices")
           << " a phase; " << show(waste, Kind::length) << " left on the reels\n";
    return ok;
}

int unbalanced_command(Args& args, Streams& io) {
    auto name = args.option("case");
    auto shed = args.option("shed");
    bool as_json = args.flag("json");
    Line line = load_line(args);
    if (!name || !shed) {
        throw UsageError(
            "give the --case whose ice is on the line and the spans it has --shed from");
    }
    if (line.structures.empty()) {
        throw InputError("the line gives its spans but no structures");
    }
    SagTension st = sag_tension(line);
    const Case& c = st.find(text::lower(*name));
    std::vector<bool> bare(line.spans.size(), false);
    for (const std::string& piece : text::split(*shed, ',')) {
        bare[find_span(line, piece)] = true;
    }
    double w = line.conductor.weight();
    std::vector<double> loads;
    for (bool b : bare) {
        loads.push_back(b ? w : c.load.vertical);
    }
    double t = c.weather.temperature;
    Settled even = settle(line, st, std::vector<double>(line.spans.size(), c.load.vertical), t);
    Settled s = settle(line, st, loads, t);
    if (as_json) {
        json::Value spans = json::Value::array();
        for (std::size_t i = 0; i < line.spans.size(); ++i) {
            spans.add(json::Value::object()
                          .put("span", span_name(line, i))
                          .put("iced", !bare[i])
                          .put("horizontal_n", s.horizontal[i])
                          .put("sag_m", s.sag[i])
                          .put("all_iced_sag_m", even.sag[i])
                          .put("greatest_n", s.greatest[i]));
        }
        json::Value swings = json::Value::array();
        for (std::size_t j = 1; j + 1 < line.structures.size(); ++j) {
            swings.add(json::Value::object()
                           .put("structure", line.structures[j].name)
                           .put("swing_m", s.shift[j] - even.shift[j]));
        }
        json::Value doc = document("unbalanced");
        doc.put("line", line.name)
            .put("case", c.weather.name)
            .put("spans", spans)
            .put("insulators", swings);
        io.out << doc.str();
        return ok;
    }
    io.out << line.name << ": the " << c.weather.name
           << " ice, still on some spans and shed from others, "
           << "final at " << show(t, Kind::temperature) << "\n\n";
    text::Table spans({"span", "ice", heading("H", Kind::force), "all iced",
                       heading("sag", Kind::length), "all iced", heading("greatest", Kind::force)});
    for (std::size_t i = 0; i < line.spans.size(); ++i) {
        spans.row({span_name(line, i), bare[i] ? "shed" : "on",
                   figure(s.horizontal[i], Kind::force), figure(even.horizontal[i], Kind::force),
                   figure(s.sag[i], Kind::length), figure(even.sag[i], Kind::length),
                   figure(s.greatest[i], Kind::force)});
    }
    text::Table swings({"structure", "swings " + thin_unit(), "toward"});
    for (std::size_t j = 1; j + 1 < line.structures.size(); ++j) {
        double d = s.shift[j] - even.shift[j];
        swings.row({line.structures[j].name, thin(std::abs(d)),
                    std::abs(d) < 5e-4 ? "" : line.structures[d > 0 ? j + 1 : j - 1].name});
    }
    io.out << spans.str() << "\n"
           << swings.str()
           << "\nthe insulators swing along the line from where the evenly iced line holds them\n";
    return ok;
}

int shield_command(Args& args, Streams& io) {
    return each_section(args, io, false, [&](const Line& line) -> int {
        if (!line.shield) {
            throw InputError("the line has no [shield] wire");
        }
        const ShieldWire& w = *line.shield;
        double t = std::isnan(w.temperature) ? line.stringing.temperature : w.temperature;
        std::vector<ShieldSpan> spans = coordinate(line);
        io.out << line.name << ": " << w.conductor.title() << " shield wire "
               << show(w.above, Kind::length) << " above the " << line.conductor.title()
               << ", strung to " << show(w.horizontal, Kind::force) << "\n"
               << "final sags at " << show(t, Kind::temperature) << ", the shield's to be at most "
               << text::fixed(100 * w.ratio, 0) << "% of the phase's\n\n";
        text::Table table({"span", heading("phase sag", Kind::length),
                           heading("shield sag", Kind::length), "ratio",
                           heading("midspan gap", Kind::length), "in", ""});
        std::vector<std::string> over;
        for (std::size_t i = 0; i < spans.size(); ++i) {
            const ShieldSpan& s = spans[i];
            bool bad = s.ratio() > w.ratio || s.separation <= 0;
            table.row({span_name(line, i), figure(s.phase_sag, Kind::length),
                       figure(s.shield_sag, Kind::length), text::fixed(100 * s.ratio(), 0) + "%",
                       figure(s.separation, Kind::length), s.closest, bad ? "check" : ""});
            if (bad) {
                over.push_back(span_name(line, i));
            }
        }
        io.out << table.str();
        if (over.empty()) {
            io.out << "\nthe shield wire stays above the phase and sags less in every span\n";
            return ok;
        }
        io.out << "\nthe shield sags too much, or comes down to the phase, in";
        for (std::size_t i = 0; i < over.size(); ++i) {
            io.out << (i == 0 ? " " : ", ") << over[i];
        }
        io.out << "\n";
        return findings;
    });
}

int template_command(Args& args, Streams& io) {
    auto weather = args.option("case");
    TemplateStyle style;
    if (auto scale = args.option("scale")) {
        std::string v(text::trim(*scale));
        auto n = text::number(v.rfind("1:", 0) == 0 ? v.substr(2) : v);
        if (!n || !(*n > 0)) {
            throw UsageError("--scale is written 1:2000");
        }
        style.scale = *n;
    }
    style.exaggeration = args.number("exaggeration").value_or(style.exaggeration);
    auto out = args.option("out");
    Line line = load_line(args);
    SagTension st = sag_tension(line);
    std::string name = weather ? text::lower(*weather) : "";
    if (name.empty()) {
        // the case that sags the ruling span deepest, as a template is drawn for
        const Case* deepest = &st.cases.front();
        for (const Case& c : st.cases) {
            if (c.final.ruling_sag > deepest->final.ruling_sag) {
                deepest = &c;
            }
        }
        name = deepest->weather.name;
    }
    std::string svg = template_svg(line, st, name, style);
    if (!out) {
        io.out << svg;
        return ok;
    }
    save(*out, svg);
    io.out << "drew the " << name << " template for " << line.name << " to " << *out << "\n";
    return ok;
}

int profile_command(Args& args, Streams& io) {
    DrawingStyle style;
    if (auto cases = args.option("cases")) {
        style.cases = text::split(text::lower(*cases), ',');
    }
    style.exaggeration = args.number("exaggeration").value_or(style.exaggeration);
    style.scale = args.number("scale").value_or(style.scale);
    auto out = args.option("out");
    // the whole line, every section at its own tension, unless one section is asked for
    auto which = args.whole("section", 1, 1000);
    Line line = read_line(args.finish(1, 1).front());
    units::prefer(line.units);
    std::vector<Line> parts = tension_sections(line);
    if (which && static_cast<std::size_t>(*which) > parts.size()) {
        throw UsageError("the line has " + std::to_string(parts.size()) +
                         (parts.size() == 1 ? " tension section" : " tension sections"));
    }
    const Line* one = which ? &parts[static_cast<std::size_t>(*which) - 1] : nullptr;
    std::string svg = one ? profile_svg(*one, sag_tension(*one), style) : profile_svg(line, style);
    if (!out) {
        io.out << svg;
        return ok;
    }
    save(*out, svg);
    io.out << "drew " << line.name << " to " << *out << "\n";
    return ok;
}

}  // namespace sw::cli
