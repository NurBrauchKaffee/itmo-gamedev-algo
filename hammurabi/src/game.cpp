#include "hammurabi/game.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace hammurabi {

namespace {

constexpr double kFoodPerPerson = 20.0;
constexpr double kSeedPerAcre = 0.5;
constexpr int kMaxWorkedAcresPerPerson = 10;
constexpr double kFatalStarvationPercent = 45.0;
constexpr int kMinPrice = 17;
constexpr int kMaxPrice = 26;

std::string formatNumber(double value, int precision) {
    if (!std::isfinite(value)) {
        return "0";
    }
    if (std::abs(value) < std::pow(10.0, -precision) / 2.0) {
        value = 0.0;
    }

    std::ostringstream out;
    out << std::fixed << std::setprecision(precision) << value;
    std::string text = out.str();

    while (text.size() > 1 && text.back() == '0') {
        text.pop_back();
    }
    if (!text.empty() && text.back() == '.') {
        text.pop_back();
    }
    return text;
}

} // namespace

Random::Random(std::uint32_t seed) : engine_(seed) {}

int Random::integer(int min, int max) {
    std::uniform_int_distribution<int> distribution(min, max);
    return distribution(engine_);
}

double Random::real(double min, double max) {
    std::uniform_real_distribution<double> distribution(min, max);
    return distribution(engine_);
}

std::string formatBushels(double value) {
    return formatNumber(value, 2);
}

std::string plural(long long n, const char* one, const char* few, const char* many) {
    long long absolute = n < 0 ? -n : n;
    long long lastTwo = absolute % 100;
    long long lastOne = absolute % 10;

    if (lastTwo >= 11 && lastTwo <= 14) {
        return many;
    }
    if (lastOne == 1) {
        return one;
    }
    if (lastOne >= 2 && lastOne <= 4) {
        return few;
    }
    return many;
}

double seedCost(long long acres) {
    if (acres <= 0) {
        return 0.0;
    }
    return static_cast<double>(acres) * kSeedPerAcre;
}

int calculateFed(int population, long long foodBushels) {
    if (population <= 0 || foodBushels <= 0) {
        return 0;
    }

    const long long affordable = foodBushels / static_cast<long long>(kFoodPerPerson);
    return static_cast<int>(std::min<long long>(population, affordable));
}

long long calculateHarvest(long long acres, int yieldPerAcre) {
    if (acres <= 0 || yieldPerAcre <= 0) {
        return 0;
    }
    return acres * static_cast<long long>(yieldPerAcre);
}

double calculateRatsLoss(double grain, double fraction) {
    if (grain <= 0.0 || fraction <= 0.0) {
        return 0.0;
    }
    return grain * std::clamp(fraction, 0.0, 1.0);
}

int calculateArrivals(int starvationDeaths, int yieldPerAcre, double grain) {
    if (starvationDeaths < 0) {
        starvationDeaths = 0;
    }
    if (grain < 0.0) {
        grain = 0.0;
    }

    const double raw = static_cast<double>(starvationDeaths) / 2.0
                     + (5.0 - static_cast<double>(yieldPerAcre)) * grain / 600.0
                     + 1.0;

    if (raw <= 0.0) {
        return 0;
    }
    if (raw >= 50.0) {
        return 50;
    }
    return static_cast<int>(raw);
}

int applyPlague(int population) {
    if (population <= 0) {
        return 0;
    }
    return population / 2;
}

double starvationPercent(int deaths, int populationBefore) {
    if (populationBefore <= 0) {
        return 0.0;
    }
    return static_cast<double>(deaths) * 100.0 / static_cast<double>(populationBefore);
}

bool isFatalStarvation(double percent) {
    return percent > kFatalStarvationPercent;
}

FinalScore calculateFinalScore(const GameState& state) {
    FinalScore score;

    const int rounds = std::max(1, state.completedRounds);
    score.averageStarvationPercent = state.starvationPercentSum / static_cast<double>(rounds);

    if (state.population > 0) {
        score.landPerPerson = static_cast<double>(state.land) / static_cast<double>(state.population);
    }

    const double p = score.averageStarvationPercent;
    const double l = score.landPerPerson;

    // Порядок и строгие неравенства взяты из задания буквально.
    if (p > 33.0 && l < 7.0) {
        score.rating = Rating::Bad;
    } else if (p > 10.0 && l < 9.0) {
        score.rating = Rating::Satisfactory;
    } else if (p > 3.0 && l < 10.0) {
        score.rating = Rating::Good;
    } else {
        score.rating = Rating::Excellent;
    }

    return score;
}

const char* ratingMessage(Rating rating) {
    switch (rating) {
    case Rating::Bad:
        return "Из-за вашей некомпетентности в управлении, народ устроил бунт, "
               "и изгнал вас из города. Теперь вы вынуждены влачить жалкое "
               "существование в изгнании.";
    case Rating::Satisfactory:
        return "Вы правили железной рукой, подобно Нерону и Ивану Грозному. "
               "Народ вздохнул с облегчением, и никто больше не желает видеть "
               "вас правителем.";
    case Rating::Good:
        return "Вы справились вполне неплохо, у вас, конечно, есть "
               "недоброжелатели, но многие хотели бы увидеть вас во главе "
               "города снова.";
    case Rating::Excellent:
        return "Фантастика! Карл Великий, Дизраэли и Джефферсон вместе не "
               "справились бы лучше.";
    }
    return "";
}

Game::Game(std::uint32_t seed) : random_(seed) {
    state_.year = 1;
    state_.population = 100;
    state_.grain = 2800.0;
    state_.land = 1000;
    state_.lastRound = RoundReport{};
    state_.hasLastRound = false;
    state_.totalStarvationDeaths = 0;
    state_.starvationPercentSum = 0.0;
    state_.completedRounds = 0;
    state_.finished = false;
    state_.defeated = false;
    state_.defeatReason.clear();
    rollPrice();
}

Game::Game(GameState state, const std::mt19937& engine)
    : state_(std::move(state)), random_(0) {
    random_.setEngine(engine);
}

void Game::rollPrice() {
    state_.pricePerAcre = random_.integer(kMinPrice, kMaxPrice);
}

std::string Game::validateDecisions(const Decisions& decisions) const {
    if (decisions.buyAcres < 0 || decisions.sellAcres < 0
        || decisions.foodBushels < 0 || decisions.plantAcres < 0) {
        return "Все значения должны быть неотрицательными.";
    }

    const long double price = static_cast<long double>(state_.pricePerAcre);

    // Сначала покупка: она оплачивается из исходного запаса пшеницы.
    const long double buyCost = static_cast<long double>(decisions.buyAcres) * price;
    if (buyCost > static_cast<long double>(state_.grain) + 1e-9L) {
        std::ostringstream message;
        message << "У вас недостаточно пшеницы, чтобы купить "
                << decisions.buyAcres << ' '
                << plural(decisions.buyAcres, "акр", "акра", "акров")
                << ": нужно " << formatBushels(static_cast<double>(buyCost))
                << " бушелей, а в амбарах "
                << formatBushels(state_.grain) << '.';
        return message.str();
    }

    const long long landAfterBuy = static_cast<long long>(state_.land) + decisions.buyAcres;
    if (decisions.sellAcres > landAfterBuy) {
        std::ostringstream message;
        message << "Вы не можете продать " << decisions.sellAcres << ' '
                << plural(decisions.sellAcres, "акр", "акра", "акров")
                << ": у города есть только " << landAfterBuy << '.';
        return message.str();
    }

    const long long landAfterTrade = landAfterBuy - decisions.sellAcres;
    if (decisions.plantAcres > landAfterTrade) {
        std::ostringstream message;
        message << "Вы не можете засеять " << decisions.plantAcres << ' '
                << plural(decisions.plantAcres, "акр", "акра", "акров")
                << ": свободной земли только " << landAfterTrade << '.';
        return message.str();
    }

    const long long maxWorked = static_cast<long long>(state_.population)
                              * kMaxWorkedAcresPerPerson;
    if (decisions.plantAcres > maxWorked) {
        std::ostringstream message;
        message << "Ваши " << state_.population << ' '
                << plural(state_.population, "житель", "жителя", "жителей")
                << " могут обработать не более " << maxWorked << ' '
                << plural(maxWorked, "акра", "акров", "акров") << '.';
        return message.str();
    }

    long double grainAfterTrade = static_cast<long double>(state_.grain)
                                - buyCost
                                + static_cast<long double>(decisions.sellAcres) * price;

    const long double requiredSeed = static_cast<long double>(seedCost(decisions.plantAcres));
    if (requiredSeed > grainAfterTrade + 1e-9L) {
        std::ostringstream message;
        message << "Не хватает пшеницы на семена: нужно "
                << formatBushels(static_cast<double>(requiredSeed))
                << " бушелей, доступно "
                << formatBushels(static_cast<double>(grainAfterTrade)) << '.';
        return message.str();
    }
    grainAfterTrade -= requiredSeed;

    if (static_cast<long double>(decisions.foodBushels) > grainAfterTrade + 1e-9L) {
        std::ostringstream message;
        message << "Не хватает пшеницы на еду: вы запросили "
                << decisions.foodBushels << " бушелей, а после посева доступно "
                << formatBushels(static_cast<double>(grainAfterTrade)) << '.';
        return message.str();
    }

    return {};
}

bool Game::processRound(const Decisions& decisions) {
    if (state_.finished) {
        return false;
    }
    if (!validateDecisions(decisions).empty()) {
        return false;
    }

    const int populationBefore = state_.population;
    const long double price = static_cast<long double>(state_.pricePerAcre);

    // 1. Торговля.
    state_.grain -= static_cast<double>(static_cast<long double>(decisions.buyAcres) * price);
    state_.grain += static_cast<double>(static_cast<long double>(decisions.sellAcres) * price);
    state_.land = static_cast<int>(static_cast<long long>(state_.land)
                                   + decisions.buyAcres - decisions.sellAcres);

    // 2. Посев.
    state_.grain -= seedCost(decisions.plantAcres);
    if (state_.grain < 0.0 && state_.grain > -1e-9) {
        state_.grain = 0.0;
    }

    RoundReport report;
    report.plantedAcres = decisions.plantAcres;

    // 3. Урожай. Урожайность определяется каждый год независимо от посева.
    const int yieldPerAcre = random_.integer(1, 6);
    report.yieldPerAcre = yieldPerAcre;
    report.harvestTotal = calculateHarvest(decisions.plantAcres, yieldPerAcre);
    state_.grain += static_cast<double>(report.harvestTotal);

    // 4. Крысы. Теряется от 0 до 7% всего зерна с учётом собранного урожая.
    const double ratsFraction = random_.real(0.0, 0.07);
    report.ratsLost = calculateRatsLoss(state_.grain, ratsFraction);
    state_.grain -= report.ratsLost;
    if (state_.grain < 0.0 && state_.grain > -1e-9) {
        state_.grain = 0.0;
    }

    // 5. Питание. Съедается только то, что действительно нужно накормленным.
    // Крысы могли уничтожить часть зерна, поэтому фактически накормить
    // удаётся не больше людей, чем позволяет оставшийся запас.
    int fed = calculateFed(populationBefore, decisions.foodBushels);
    const long long grainFedLimit = static_cast<long long>(
        std::floor(state_.grain / kFoodPerPerson + 1e-9));
    if (grainFedLimit < fed) {
        fed = static_cast<int>(std::max<long long>(0, grainFedLimit));
    }
    state_.grain -= static_cast<double>(fed) * kFoodPerPerson;
    if (state_.grain < 0.0 && state_.grain > -1e-9) {
        state_.grain = 0.0;
    }

    // 6. Голод.
    const int starvationDeaths = populationBefore - fed;
    report.starvationDeaths = starvationDeaths;
    state_.population = fed;

    const double percent = starvationPercent(starvationDeaths, populationBefore);
    state_.totalStarvationDeaths += starvationDeaths;
    state_.starvationPercentSum += percent;
    ++state_.completedRounds;

    state_.lastRound = report;
    state_.hasLastRound = true;

    if (isFatalStarvation(percent)) {
        state_.finished = true;
        state_.defeated = true;
        state_.defeatReason = "Более 45% населения умерло от голода за один год.";
        return true;
    }

    if (state_.population <= 0) {
        state_.finished = true;
        state_.defeated = true;
        state_.defeatReason = "Всё население города погибло.";
        return true;
    }

    // 7. Прибытие жителей. Используется запас пшеницы после питания.
    report.arrivals = calculateArrivals(starvationDeaths, yieldPerAcre, state_.grain);
    state_.population += report.arrivals;

    // 8. Чума с вероятностью 15%.
    if (random_.real(0.0, 1.0) < 0.15) {
        report.plague = true;
        state_.population = applyPlague(state_.population);
    }

    state_.lastRound = report;

    if (state_.population <= 0) {
        state_.finished = true;
        state_.defeated = true;
        state_.defeatReason = "Чума уничтожила последних жителей города.";
        return true;
    }

    ++state_.year;
    if (state_.year > 10) {
        state_.finished = true;
        state_.defeated = false;
        return true;
    }

    rollPrice();
    return true;
}

std::optional<FinalScore> Game::finalScore() const {
    if (!state_.finished || state_.defeated) {
        return std::nullopt;
    }
    return calculateFinalScore(state_);
}

} // namespace hammurabi
