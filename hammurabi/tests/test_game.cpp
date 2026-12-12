#include "hammurabi/game.hpp"
#include "hammurabi/save_manager.hpp"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <random>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string& description) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << description << '\n';
    }
}

void checkNear(double actual, double expected, double tolerance,
               const std::string& description) {
    if (std::abs(actual - expected) > tolerance) {
        ++failures;
        std::cerr << "FAIL: " << description << " (ожидалось " << expected
                  << ", получено " << actual << ")\n";
    }
}

hammurabi::Decisions safeDecisions(const hammurabi::GameState& state) {
    hammurabi::Decisions decisions;

    const long long neededFood = 20LL * state.population;
    long double available = state.grain;

    if (available < static_cast<long double>(neededFood)) {
        const long double deficit = static_cast<long double>(neededFood) - available;
        const long long neededAcres =
            static_cast<long long>(std::ceil(static_cast<double>(deficit / state.pricePerAcre)));
        decisions.sellAcres = std::min<long long>(state.land, neededAcres);
        available += static_cast<long double>(decisions.sellAcres) * state.pricePerAcre;
    }

    const long long food = std::min<long long>(
        neededFood, static_cast<long long>(std::floor(available)));
    decisions.foodBushels = food;
    available -= static_cast<long double>(food);

    long long plant = std::min<long long>(
        static_cast<long long>(state.land) - decisions.sellAcres,
        10LL * state.population);
    const long long affordable = static_cast<long long>(
        std::floor(available / 0.5L));
    plant = std::min(plant, affordable);
    if (plant < 0) {
        plant = 0;
    }
    decisions.plantAcres = plant;
    return decisions;
}

void testNewGame() {
    hammurabi::Game game(12345);
    const auto& state = game.state();

    check(state.year == 1, "новая игра: год 1");
    check(state.population == 100, "новая игра: население 100");
    checkNear(state.grain, 2800.0, 1e-9, "новая игра: пшеница 2800");
    check(state.land == 1000, "новая игра: земля 1000");
    check(state.pricePerAcre >= 17 && state.pricePerAcre <= 26,
          "новая игра: цена акра 17..26");
    check(!state.hasLastRound, "новая игра: нет доклада о прошлом годе");
    check(state.completedRounds == 0, "новая игра: 0 завершённых раундов");
    check(!game.finalScore().has_value(), "новая игра: оценки ещё нет");
}

void testBuyAndSeedAccounting() {
    hammurabi::Game game(777);
    const hammurabi::GameState before = game.state();
    hammurabi::Decisions decisions;
    decisions.buyAcres = 10;
    decisions.foodBushels = 2000;
    decisions.plantAcres = 0;

    check(game.validateDecisions(decisions).empty(), "покупка: решения допустимы");
    check(game.processRound(decisions), "покупка: раунд обработан");

    const hammurabi::GameState& after = game.state();
    check(after.land == before.land + 10, "покупка: земля увеличилась на 10");
    const double expectedGrain = before.grain - 10.0 * before.pricePerAcre
                               - after.lastRound.ratsLost - 2000.0;
    checkNear(after.grain, expectedGrain, 1e-6,
              "покупка: пшеница уменьшилась на стоимость и питание");
    checkNear(hammurabi::seedCost(0), 0.0, 1e-12, "семена: 0 акров стоят 0");
    checkNear(hammurabi::seedCost(1), 0.5, 1e-12, "семена: 1 акр стоит 0.5");
    checkNear(hammurabi::seedCost(101), 50.5, 1e-12,
              "семена: 101 акр стоят 50.5");
}

void testSellAccounting() {
    hammurabi::Game game(778);
    const hammurabi::GameState before = game.state();
    hammurabi::Decisions decisions;
    decisions.sellAcres = 10;
    decisions.foodBushels = 2000;
    decisions.plantAcres = 0;

    check(game.validateDecisions(decisions).empty(), "продажа: решения допустимы");
    check(game.processRound(decisions), "продажа: раунд обработан");

    const hammurabi::GameState& after = game.state();
    check(after.land == before.land - 10, "продажа: земля уменьшилась на 10");
    const double expectedGrain = before.grain + 10.0 * before.pricePerAcre
                               - after.lastRound.ratsLost - 2000.0;
    checkNear(after.grain, expectedGrain, 1e-6,
              "продажа: пшеница увеличилась на выручку");
}

void testRejectedDecisionsDoNotChangeState() {
    hammurabi::Game game(999);
    const hammurabi::GameState before = game.state();

    hammurabi::Decisions tooExpensive;
    tooExpensive.buyAcres = 1'000'000;
    check(!game.validateDecisions(tooExpensive).empty(),
          "нельзя купить землю при недостатке пшеницы");
    check(!game.processRound(tooExpensive), "недопустимая покупка не применяется");

    hammurabi::Decisions tooMuchLand;
    tooMuchLand.sellAcres = 1001;
    check(!game.validateDecisions(tooMuchLand).empty(),
          "нельзя продать больше земли, чем есть");
    check(!game.processRound(tooMuchLand), "недопустимая продажа не применяется");

    hammurabi::Decisions tooMuchPlanting;
    tooMuchPlanting.plantAcres = 1001;
    check(!game.validateDecisions(tooMuchPlanting).empty(),
          "нельзя засеять больше земли, чем есть");
    check(!game.processRound(tooMuchPlanting), "недопустимый посев не применяется");

    hammurabi::Decisions tooManyAcresForPeople;
    tooManyAcresForPeople.plantAcres = 1001;
    tooManyAcresForPeople.buyAcres = 1;
    // После покупки земли станет 1001, но 100 жителей обрабатывают только 1000.
    check(!game.validateDecisions(tooManyAcresForPeople).empty(),
          "нельзя засеять больше, чем обрабатывают жители");

    hammurabi::Decisions negative;
    negative.foodBushels = -1;
    check(!game.validateDecisions(negative).empty(),
          "отрицательное значение отклоняется");

    hammurabi::Decisions noFood;
    noFood.foodBushels = 1'000'000;
    const std::string noFoodError = game.validateDecisions(noFood);
    check(noFoodError.find("на еду") != std::string::npos,
          "нехватка пшеницы на еду отклоняется");

    hammurabi::GameState poorState;
    poorState.year = 1;
    poorState.population = 100;
    poorState.grain = 10.0;
    poorState.land = 1000;
    poorState.pricePerAcre = 20;
    hammurabi::Game poorGame(poorState, std::mt19937(5));
    hammurabi::Decisions noSeed;
    noSeed.plantAcres = 100;
    const std::string noSeedError = poorGame.validateDecisions(noSeed);
    check(noSeedError.find("семена") != std::string::npos,
          "нехватка пшеницы на семена отклоняется");

    const hammurabi::GameState& after = game.state();
    check(after.year == before.year && after.population == before.population,
          "отклонённые решения: население и год не изменены");
    checkNear(after.grain, before.grain, 1e-12,
              "отклонённые решения: пшеница не изменена");
    check(after.land == before.land, "отклонённые решения: земля не изменена");
}

void testHarvestRatsAndStarvation() {
    checkNear(hammurabi::calculateRatsLoss(1000.0, 0.07), 70.0, 1e-12,
              "крысы: 7% от 1000 = 70");
    checkNear(hammurabi::calculateRatsLoss(1000.0, 0.0), 0.0, 1e-12,
              "крысы: 0% = 0");
    checkNear(hammurabi::calculateRatsLoss(1000.0, 1.0), 1000.0, 1e-12,
              "крысы: защита от доли больше единицы");

    hammurabi::GameState state;
    state.year = 1;
    state.population = 100;
    state.grain = 10000.0;
    state.land = 1000;
    state.pricePerAcre = 20;
    state.completedRounds = 0;
    state.hasLastRound = false;

    hammurabi::Game game(state, std::mt19937(42));
    hammurabi::Decisions decisions;
    decisions.foodBushels = 1980;
    decisions.plantAcres = 100;

    check(game.processRound(decisions), "урожай/крысы: раунд обработан");
    const auto& result = game.state();
    const auto& report = result.lastRound;

    check(report.yieldPerAcre >= 1 && report.yieldPerAcre <= 6,
          "урожайность в диапазоне 1..6");
    check(report.harvestTotal == 100LL * report.yieldPerAcre,
          "собранный урожай = акры * урожайность");
    check(report.ratsLost >= 0.0, "крысы: потери неотрицательны");
    check(report.ratsLost <= 0.07 * (10000.0 - hammurabi::seedCost(100)
                                    + static_cast<double>(report.harvestTotal)) + 1e-9,
          "крысы: потери не более 7% с учётом урожая");
    check(report.starvationDeaths == 1,
          "голод: 1980 бушелей кормят 99 из 100 человек");
    checkNear(hammurabi::starvationPercent(1, 100), 1.0, 1e-12,
              "голод: процент считается от населения до голода");

    const double grainAfterHarvest = 10000.0 - hammurabi::seedCost(100)
                                   + static_cast<double>(report.harvestTotal);
    checkNear(result.grain, grainAfterHarvest - report.ratsLost - 1980.0, 1e-6,
              "баланс пшеницы после урожая, крыс и питания");
}

void testNoNegativeGrain() {
    hammurabi::GameState state;
    state.year = 1;
    state.population = 100;
    state.grain = 1000.0;
    state.land = 1000;
    state.pricePerAcre = 20;

    hammurabi::Game game(state, std::mt19937(123));
    hammurabi::Decisions decisions;
    decisions.foodBushels = 1000;
    check(game.processRound(decisions), "баланс: раунд обработан");
    check(game.state().grain >= 0.0,
          "крысы и питание не делают запас пшеницы отрицательным");
    check(game.state().population >= 0,
          "население не становится отрицательным");
}

void testStarvationThreshold() {
    check(!hammurabi::isFatalStarvation(45.0),
          "ровно 45% не является поражением");
    check(hammurabi::isFatalStarvation(45.0001),
          "более 45% является поражением");
    checkNear(hammurabi::starvationPercent(45, 100), 45.0, 1e-12,
              "45 умерших из 100 = 45%");
    checkNear(hammurabi::starvationPercent(1, 3), 100.0 / 3.0, 1e-12,
              "процент от исходного населения раунда");

    hammurabi::GameState state;
    state.year = 1;
    state.population = 100;
    state.grain = 5000.0;
    state.land = 1000;
    state.pricePerAcre = 20;

    hammurabi::Game fortyFive(state, std::mt19937(11));
    hammurabi::Decisions decisions;
    decisions.foodBushels = 1100; // ровно 55 человек, 45 умерших
    check(fortyFive.processRound(decisions), "порог 45%: раунд обработан");
    check(fortyFive.state().lastRound.starvationDeaths == 45,
          "порог 45%: умерло ровно 45 человек");
    check(!fortyFive.state().defeated,
          "порог 45%: ровно 45% не считается поражением");

    hammurabi::Game fortySix(state, std::mt19937(11));
    decisions.foodBushels = 1080; // 54 человека, 46 умерших
    check(fortySix.processRound(decisions), "порог 45%: второй раунд обработан");
    check(fortySix.state().lastRound.starvationDeaths == 46,
          "порог 45%: умерло 46 человек");
    check(fortySix.state().defeated,
          "порог 45%: более 45% — поражение");
}

void testArrivals() {
    check(hammurabi::calculateArrivals(0, 6, 0.0) == 1,
          "прибытие: минимальная формула даёт 1");
    check(hammurabi::calculateArrivals(0, 6, 2800.0) == 0,
          "прибытие: отрицательный результат ограничен нулём");
    check(hammurabi::calculateArrivals(100, 1, 0.0) == 50,
          "прибытие: результат ограничен 50");
    check(hammurabi::calculateArrivals(10, 1, 600.0) == 10,
          "прибытие: формула с дробной частью");
    check(hammurabi::calculateArrivals(3, 2, 300.0) == 4,
          "прибытие: ещё один расчёт по формуле");
}

void testPlague() {
    check(hammurabi::applyPlague(101) == 50, "чума: 101 -> 50");
    check(hammurabi::applyPlague(100) == 50, "чума: 100 -> 50");
    check(hammurabi::applyPlague(1) == 0, "чума: 1 -> 0");
    check(hammurabi::applyPlague(0) == 0, "чума: 0 -> 0");
}

void testScore() {
    using hammurabi::Rating;

    hammurabi::GameState state;
    state.completedRounds = 10;
    state.population = 100;
    state.land = 1000;

    state.starvationPercentSum = 34.0 * 10.0;
    state.land = 690;
    check(hammurabi::calculateFinalScore(state).rating == Rating::Bad,
          "оценка: P > 33 и L < 7 — плохо");

    state.starvationPercentSum = 11.0 * 10.0;
    state.land = 890;
    check(hammurabi::calculateFinalScore(state).rating == Rating::Satisfactory,
          "оценка: P > 10 и L < 9 — удовлетворительно");

    state.starvationPercentSum = 4.0 * 10.0;
    state.land = 990;
    check(hammurabi::calculateFinalScore(state).rating == Rating::Good,
          "оценка: P > 3 и L < 10 — хорошо");

    state.starvationPercentSum = 4.0 * 10.0;
    state.land = 1000;
    check(hammurabi::calculateFinalScore(state).rating == Rating::Excellent,
          "оценка: иначе — отлично");

    state.starvationPercentSum = 34.0 * 10.0;
    state.land = 950;
    check(hammurabi::calculateFinalScore(state).rating == Rating::Good,
          "оценка: проверяется строго в заданном порядке");

    state.starvationPercentSum = 34.0 * 10.0;
    state.land = 1200;
    check(hammurabi::calculateFinalScore(state).rating == Rating::Excellent,
          "оценка: при L >= 10 срабатывает ветка «иначе»");
}

void testEarlyDefeatHasNoScore() {
    hammurabi::GameState state;
    state.year = 1;
    state.population = 100;
    state.grain = 1000.0;
    state.land = 1000;
    state.pricePerAcre = 20;

    hammurabi::Game game(state, std::mt19937(7));
    hammurabi::Decisions decisions;
    decisions.foodBushels = 0;

    check(game.processRound(decisions), "поражение: раунд обработан");
    check(game.state().defeated, "поражение: игра завершена поражением");
    check(game.state().finished, "поражение: игра завершена");
    check(!game.finalScore().has_value(), "поражение: итоговая оценка не выставляется");
    check(game.state().completedRounds == 1, "поражение: раунд засчитан");
}

void testTenRoundsAndFinalScore() {
    constexpr std::uint32_t seed = 2024;
    hammurabi::Game game(seed);

    int guard = 0;
    while (!game.state().finished && guard < 20) {
        const hammurabi::Decisions decisions = safeDecisions(game.state());
        const std::string error = game.validateDecisions(decisions);
        if (!error.empty()) {
            std::cerr << "FAIL: стратегия теста выдала недопустимые решения: "
                      << error << '\n';
            ++failures;
            return;
        }
        game.processRound(decisions);
        ++guard;
    }

    check(game.state().completedRounds == 10,
          "10 раундов: завершено ровно 10 раундов");
    check(game.state().year == 11, "10 раундов: год становится 11");
    check(game.state().finished, "10 раундов: игра завершена");
    check(!game.state().defeated, "10 раундов: нет досрочного поражения");
    check(game.finalScore().has_value(), "10 раундов: итоговая оценка доступна");

    if (const auto score = game.finalScore()) {
        checkNear(score->averageStarvationPercent,
                  game.state().starvationPercentSum / 10.0, 1e-12,
                  "10 раундов: P = сумма процентов / 10");
        checkNear(score->landPerPerson,
                  static_cast<double>(game.state().land) / game.state().population,
                  1e-12, "10 раундов: L = земля / население");
    }
}

void testSaveLoad() {
    const std::string path = "hammurabi_test_save.tmp";
    std::remove(path.c_str());

    hammurabi::Game game(31337);
    hammurabi::Decisions decisions = safeDecisions(game.state());
    check(game.processRound(decisions), "сохранение: раунд обработан");

    std::string error;
    check(hammurabi::saveGame(path, game, error),
          "сохранение: файл записан (" + error + ")");
    check(hammurabi::saveExists(path), "сохранение: файл существует");

    hammurabi::Game loaded(0);
    check(hammurabi::loadGame(path, loaded, error),
          "загрузка: файл прочитан (" + error + ")");

    const auto& original = game.state();
    const auto& restored = loaded.state();
    check(restored.year == original.year, "загрузка: год совпадает");
    check(restored.population == original.population, "загрузка: население совпадает");
    checkNear(restored.grain, original.grain, 1e-9, "загрузка: пшеница совпадает");
    check(restored.land == original.land, "загрузка: земля совпадает");
    check(restored.pricePerAcre == original.pricePerAcre, "загрузка: цена совпадает");
    check(restored.hasLastRound == original.hasLastRound,
          "загрузка: наличие прошлого раунда совпадает");
    check(restored.lastRound.starvationDeaths == original.lastRound.starvationDeaths,
          "загрузка: голод прошлого года совпадает");
    check(restored.lastRound.arrivals == original.lastRound.arrivals,
          "загрузка: прибытие прошлого года совпадает");
    check(restored.lastRound.plague == original.lastRound.plague,
          "загрузка: чума прошлого года совпадает");
    check(restored.lastRound.harvestTotal == original.lastRound.harvestTotal,
          "загрузка: урожай прошлого года совпадает");
    checkNear(restored.lastRound.ratsLost, original.lastRound.ratsLost, 1e-12,
              "загрузка: крысы прошлого года совпадают");
    check(restored.totalStarvationDeaths == original.totalStarvationDeaths,
          "загрузка: суммарный голод совпадает");
    checkNear(restored.starvationPercentSum, original.starvationPercentSum, 1e-12,
              "загрузка: сумма процентов совпадает");
    check(restored.completedRounds == original.completedRounds,
          "загрузка: число раундов совпадает");

    std::mt19937 originalEngine = game.randomEngine();
    std::mt19937 restoredEngine = loaded.randomEngine();
    check(originalEngine == restoredEngine, "загрузка: состояние ГСЧ совпадает");
    for (int i = 0; i < 10; ++i) {
        check(originalEngine() == restoredEngine(), "загрузка: следующее ГСЧ совпадает");
    }

    check(hammurabi::removeSave(path), "сохранение: файл удалён");
}

void testCorruptSaveDoesNotCrash() {
    const std::string path = "hammurabi_corrupt_save.tmp";

    {
        std::ofstream output(path);
        output << "это не сохранение\n";
    }
    hammurabi::Game game(0);
    std::string error;
    check(!hammurabi::loadGame(path, game, error), "повреждённый файл отклонён");
    check(!error.empty(), "повреждённый файл: есть описание ошибки");

    {
        std::ofstream output(path);
        output << "hammurabi-save-v1\n";
        output << "year=2\n";
        output << "population=abc\n";
    }
    check(!hammurabi::loadGame(path, game, error),
          "сохранение с нечисловым полем отклонено");

    {
        std::ofstream output(path);
        output << "hammurabi-save-v1\n";
        output << "year=1\n";
        output << "population=100\n";
        output << "grain=-5\n";
    }
    check(!hammurabi::loadGame(path, game, error),
          "сохранение с отрицательной пшеницей отклонено");

    std::remove(path.c_str());
}

} // namespace

int main() {
    testNewGame();
    testBuyAndSeedAccounting();
    testSellAccounting();
    testRejectedDecisionsDoNotChangeState();
    testHarvestRatsAndStarvation();
    testNoNegativeGrain();
    testStarvationThreshold();
    testArrivals();
    testPlague();
    testScore();
    testEarlyDefeatHasNoScore();
    testTenRoundsAndFinalScore();
    testSaveLoad();
    testCorruptSaveDoesNotCrash();

    if (failures == 0) {
        std::cout << "Все тесты игровой логики пройдены.\n";
        return 0;
    }
    std::cerr << "Провалено проверок: " << failures << '\n';
    return 1;
}
