// The texts of a count with its name, one or many, which the panels and the messages of the authoring mode
// share (Mu/CountText.hpp, a part of the P-0053).
#include <doctest/doctest.h>

#include <string_view>

#include "Mu/CountText.hpp"

TEST_CASE("a count comes with the name of one for 1, and with that of many for any other, 0 included") {
    CHECK(mu::Counted(0, "class", "classes") == "0 classes");
    CHECK(mu::Counted(1, "class", "classes") == "1 class");
    CHECK(mu::Counted(2, "class", "classes") == "2 classes");
    CHECK(mu::Counted(21, "class", "classes") == "21 classes");

    CHECK(std::string_view(mu::NameOfCount(0, "animação", "animações")) == "animações");
    CHECK(std::string_view(mu::NameOfCount(1, "animação", "animações")) == "animação");
    CHECK(std::string_view(mu::NameOfCount(2, "animação", "animações")) == "animações");
}
