#include "spanwright/chart.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

sw::SagTension kettle() {
    return sw::sag_tension(sw::parse_line(
        "[line]\nconductor = Drake\nspans = 268, 305, 331\n"
        "[stringing]\ntemperature = 15 C\ntension = 28 kN\n[weather heavy]\ndistrict = heavy\n"));
}

}  // namespace

TEST_CASE("a range runs from its start by its step and ends on its end") {
    CHECK(sw::ChartRange{-10, 10, 5}.temperatures() == std::vector<double>{-10, -5, 0, 5, 10});
    CHECK(sw::ChartRange{0, 12, 5}.temperatures() == std::vector<double>{0, 5, 10, 12});
    auto tenths = sw::ChartRange{0, 1, 0.1}.temperatures();
    CHECK(tenths.size() == 11);
    CHECK(tenths.back() == 1);
    CHECK_THROWS_AS(sw::ChartRange({10, 0, 5}).temperatures(), sw::DesignError);
    CHECK_THROWS_AS(sw::ChartRange({0, 10, 0}).temperatures(), sw::DesignError);
    CHECK_THROWS_AS(sw::ChartRange({0, 100, 0.1}).temperatures(), sw::DesignError);
    CHECK_THROWS_AS(sw::ChartRange({0, INFINITY, 1}).temperatures(), sw::DesignError);
}

TEST_CASE("the chart at the stringing temperature is the strung state") {
    sw::SagTension st = kettle();
    auto rows = sw::stringing_chart(st, {-20, 50, 5}, sw::Stage::initial);
    REQUIRE(rows.size() == 15);
    const sw::ChartRow& at15 = rows[7];
    CHECK(at15.temperature == 15);
    CHECK_THAT(at15.hang.horizontal, WithinRel(28000, 1e-10));
    CHECK_THAT(at15.hang.ruling_sag, WithinRel(st.cases[0].initial.ruling_sag, 1e-10));
}

TEST_CASE("the tension falls and the sags deepen as it warms, and more so once final") {
    sw::SagTension st = kettle();
    auto fresh = sw::stringing_chart(st, {-20, 50, 10}, sw::Stage::initial);
    auto final = sw::stringing_chart(st, {-20, 50, 10}, sw::Stage::final);
    REQUIRE(fresh.size() == final.size());
    for (std::size_t i = 0; i < fresh.size(); ++i) {
        INFO(fresh[i].temperature);
        CHECK(final[i].hang.horizontal < fresh[i].hang.horizontal);
        CHECK(final[i].hang.ruling_sag > fresh[i].hang.ruling_sag);
        REQUIRE(fresh[i].hang.sags.size() == 3);
        if (i > 0) {
            CHECK(fresh[i].hang.horizontal < fresh[i - 1].hang.horizontal);
            CHECK(fresh[i].hang.sags[2] > fresh[i - 1].hang.sags[2]);
        }
    }
}
