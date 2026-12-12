#!/usr/bin/env python3
"""Интеграционные проверки консольной игры через перенаправление ввода."""

import os
import re
import subprocess
import sys
import tempfile
import shutil

BUY_PROMPT = "повелеваешь купить?"
SELL_PROMPT = "повелеваешь продать?"
FOOD_PROMPT = "повелеваешь съесть?"
PLANT_PROMPT = "повелеваешь засеять?"


class Failure(Exception):
    pass


def require(condition, message):
    if not condition:
        raise Failure(message)


def make_env(directory):
    env = os.environ.copy()
    env["HAMMURABI_SAVE"] = os.path.join(directory, "save.txt")
    env["HAMMURABI_SEED"] = "2024"
    return env


def run_game(binary, directory, input_text, timeout=30):
    return subprocess.run(
        [binary],
        input=input_text,
        text=True,
        encoding="utf-8",
        capture_output=True,
        cwd=directory,
        env=make_env(directory),
        timeout=timeout,
    )


def read_save(path):
    values = {}
    with open(path, "r", encoding="utf-8") as handle:
        lines = handle.read().splitlines()
    require(lines and lines[0] == "hammurabi-save-v1", "неверный заголовок сохранения")
    for line in lines[1:]:
        if "=" in line:
            key, value = line.split("=", 1)
            values[key] = value
    return values


def parse_state(text):
    population = re.search(r"Население города сейчас составляет (\d+)", text)
    land = re.search(r"Город сейчас занимает (\d+)", text)
    price = re.search(r"стоит сейчас (\d+)", text)
    grain = re.search(r"В амбарах ([\d.]+)\s+бушел", text)
    if grain is None:
        grain = re.search(r"сейчас в амбарах ([\d.]+)\s+бушел", text)
    if grain is None:
        grain = re.search(r"оставив ([\d.]+)\s+бушел", text)
    require(population and land and price and grain,
            "не удалось разобрать доклад правителя:\n" + text)
    return {
        "population": int(population.group(1)),
        "land": int(land.group(1)),
        "price": int(price.group(1)),
        "grain": float(grain.group(1)),
    }


class Interactive:
    def __init__(self, binary, directory):
        self.buffer = ""
        self.process = subprocess.Popen(
            [binary],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            encoding="utf-8",
            bufsize=1,
            cwd=directory,
            env=make_env(directory),
        )

    def read_until(self, token):
        while token not in self.buffer:
            character = self.process.stdout.read(1)
            if character == "":
                raise Failure(
                    "процесс завершился до появления ожидаемого текста "
                    f"{token!r}. Получено:\n{self.buffer[-3000:]}"
                )
            self.buffer += character
        index = self.buffer.find(token) + len(token)
        result, self.buffer = self.buffer[:index], self.buffer[index:]
        return result

    def send(self, text):
        self.process.stdin.write(text)
        self.process.stdin.flush()

    def finish(self):
        rest = self.buffer + self.process.stdout.read()
        code = self.process.wait(timeout=30)
        return code, rest


def plan_round(state):
    population = state["population"]
    grain = state["grain"]
    land = state["land"]
    price = state["price"]

    needed_food = population * 20
    sell = 0
    if grain < needed_food:
        deficit = needed_food - grain
        sell = min(land, int(-(-deficit // price)))

    budget = grain + sell * price
    food = min(needed_food, int(budget))
    available_for_seed = budget - food
    plant = min(land - sell, population * 10, int(available_for_seed / 0.5))
    plant = max(0, plant)
    return 0, sell, food, plant


def test_full_game(binary, directory):
    game = Interactive(binary, directory)
    report = game.read_until(BUY_PROMPT)
    state = parse_state(report)

    for round_number in range(1, 11):
        buy, sell, food, plant = plan_round(state)
        game.send(f"{buy}\n")
        game.read_until(SELL_PROMPT)
        game.send(f"{sell}\n")
        game.read_until(FOOD_PROMPT)
        game.send(f"{food}\n")
        game.read_until(PLANT_PROMPT)
        game.send(f"{plant}\n")

        if round_number < 10:
            report = game.read_until(BUY_PROMPT)
            require("О повелитель, пощади нас" not in report,
                    f"раунд {round_number}: стратегия предложила недопустимые решения")
            state = parse_state(report)

    code, tail = game.finish()
    full_output = tail
    require(code == 0, f"полная игра завершилась с кодом {code}:\n{tail}")
    require("Среднегодовой процент умерших от голода" in full_output,
            "после 10 раундов не выведена статистика P:\n" + full_output)
    require("Количество акров земли на одного жителя" in full_output,
            "после 10 раундов не выведена статистика L:\n" + full_output)
    require("Правление окончено досрочно" not in full_output,
            "полная игра неожиданно закончилась поражением:\n" + full_output)
    require(not os.path.exists(os.path.join(directory, "save.txt")),
            "после завершения игры сохранение не удалено")


def test_new_game_and_quit(binary, directory):
    result = run_game(binary, directory, "q\n")
    require(result.returncode == 0, "выход из новой игры завершился с ошибкой")
    require(result.stdout.startswith("Правитель Египта"),
            "неверное название игры")
    require(result.stdout.count("введи q") == 1,
            "подсказка о выходе должна выводиться только один раз")
    require("Нажмите Enter" not in result.stdout,
            "лишнее приглашение нажать Enter после доклада")
    require("в году 1" in result.stdout, "не выведен первый год")
    require("Прогресс сохранён" in result.stdout, "нет сообщения о сохранении")
    save_path = os.path.join(directory, "save.txt")
    require(os.path.exists(save_path), "файл сохранения не создан")
    save = read_save(save_path)
    require(save["year"] == "1", "в сохранении неверный год")
    require(save["population"] == "100", "в сохранении неверное население")
    require(save["land"] == "1000", "в сохранении неверное количество земли")
    require(save["grain"] == "2800", "в сохранении неверная пшеница")


def test_resume(binary, directory):
    test_new_game_and_quit(binary, directory)
    result = run_game(binary, directory, "1\nq\n")
    require(result.returncode == 0, "продолжение игры завершилось с ошибкой")
    require("Найдено сохранение" in result.stdout, "не найдено сохранение")
    require("Продолжаем предыдущую игру" in result.stdout, "игра не продолжилась")
    require("в году 1" in result.stdout, "после загрузки неверный год")


def test_resume_after_round(binary, directory):
    first = run_game(binary, directory, "0\n0\n2000\n0\nq\n")
    require(first.returncode == 0, "первый запуск для продолжения завершился с ошибкой")
    require("Мы ничего не собрали" in first.stdout,
            "при нулевом посеве неверно описан урожай")
    require(re.search(r"сейчас в амбарах \d+ бушел", first.stdout) is not None,
            "количество пшеницы в амбарах выводится не целым числом")
    require("по 1 бушелю с акра" not in first.stdout
            and "по 2 бушеля с акра" not in first.stdout
            and "по 3 бушеля с акра" not in first.stdout
            and "по 4 бушеля с акра" not in first.stdout
            and "по 5 бушелей с акра" not in first.stdout
            and "по 6 бушелей с акра" not in first.stdout,
            "при нулевом посеве всё ещё выводится урожайность")
    save_path = os.path.join(directory, "save.txt")
    save = read_save(save_path)
    require(save["year"] == "2", "после одного раунда в сохранении не год 2")

    second = run_game(binary, directory, "1\nq\n")
    require(second.returncode == 0, "повторный запуск завершился с ошибкой")
    require("Продолжаем предыдущую игру" in second.stdout,
            "сохранённая игра не продолжилась")
    require("в году 2" in second.stdout,
            "после загрузки не показан второй год")
    require(f"Население города сейчас составляет {save['population']} человек"
            in second.stdout or
            f"Население города сейчас составляет {save['population']} человека"
            in second.stdout,
            "после загрузки неверное население")
    require(f"Город сейчас занимает {save['land']} акр" in second.stdout,
            "после загрузки неверное количество земли")


def test_new_game_with_existing_save(binary, directory):
    test_new_game_and_quit(binary, directory)
    result = run_game(binary, directory, "2\nq\n")
    require(result.returncode == 0, "новая игра при сохранении завершилась с ошибкой")
    require("Начинаем новую игру" in result.stdout, "не выбран старт новой игры")
    require("в году 1" in result.stdout, "новая игра началась не с первого года")
    save = read_save(os.path.join(directory, "save.txt"))
    require(save["year"] == "1", "старое сохранение не заменено новым")


def test_corrupt_save(binary, directory):
    path = os.path.join(directory, "save.txt")
    with open(path, "w", encoding="utf-8") as handle:
        handle.write("это точно не сохранение\n")
    result = run_game(binary, directory, "q\n")
    require(result.returncode == 0, "повреждённое сохранение привело к аварийному завершению")
    require("Сохранение повреждено" in result.stdout,
            "не выведено предупреждение о повреждённом сохранении")
    require("в году 1" in result.stdout, "после повреждённого сохранения не начата новая игра")
    save = read_save(path)
    require(save["year"] == "1", "новое сохранение после повреждения некорректно")


def test_invalid_input(binary, directory):
    script = (
        "abc\n"
        "-5\n"
        "0\n"
        "999999999999999999999\n"
        "2000\n"
        "0\n"
        "0\n"
        "0\n"
        "2000\n"
        "0\n"
        "q\n"
    )
    result = run_game(binary, directory, script, timeout=30)
    require(result.returncode == 0, "некорректный ввод привёл к аварийному завершению")
    require("это не целое число" in result.stdout, "буквенный ввод не отклонён")
    require("слишком велико" in result.stdout, "переполнение не отклонено")
    require("О повелитель, пощади нас" in result.stdout,
            "недопустимые решения не привели к предупреждению правителя")
    require("Все значения должны быть неотрицательными" not in result.stdout,
            "игроку показан лишний технический текст ошибки")
    save = read_save(os.path.join(directory, "save.txt"))
    require(save["year"] == "2", "после корректного повторного ввода год не изменился")
    require(int(save["population"]) > 0, "население повреждено некорректным вводом")


def main():
    if len(sys.argv) != 2:
        print("Использование: integration.py <путь к игре>", file=sys.stderr)
        return 2
    binary = os.path.abspath(sys.argv[1])
    require(os.path.exists(binary), f"исполняемый файл не найден: {binary}")

    scenarios = [
        ("новая игра и выход", test_new_game_and_quit),
        ("продолжение сохранения", test_resume),
        ("продолжение после сыгранного раунда", test_resume_after_round),
        ("новая игра при существующем сохранении", test_new_game_with_existing_save),
        ("повреждённое сохранение", test_corrupt_save),
        ("некорректный ввод", test_invalid_input),
        ("полная игра из 10 раундов", test_full_game),
    ]

    temp_root = "/tmp/opencode" if os.path.isdir("/tmp/opencode") else None
    failures = 0
    for name, scenario in scenarios:
        directory = tempfile.mkdtemp(prefix="hammurabi_test_", dir=temp_root)
        try:
            scenario(binary, directory)
            print(f"OK: {name}")
        except (Failure, subprocess.TimeoutExpired) as error:
            failures += 1
            print(f"FAIL: {name}: {error}", file=sys.stderr)
        finally:
            shutil.rmtree(directory, ignore_errors=True)

    if failures:
        print(f"Провалено интеграционных сценариев: {failures}", file=sys.stderr)
        return 1
    print("Все интеграционные сценарии пройдены.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
