"""Проверка меню и сохранения в изолированной временной SQLite-базе."""
from pathlib import Path
import sqlite3
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
binary = root / "build" / "autoservice"
with tempfile.TemporaryDirectory() as directory:
    database = Path(directory) / "test.db"

    def run(commands):
        return subprocess.run(
            [str(binary), str(database)], input=commands, text=True,
            capture_output=True, check=True, timeout=10, cwd=directory
        ).stdout

    def rows(table):
        with sqlite3.connect(database) as connection:
            return connection.execute("SELECT * FROM " + table + " ORDER BY id").fetchall()

    assert "Автомобилей: 0" in run("6\n0\n")
    run("1\n2\nИван Петров\nAS001\n1\n2\nАнна\nAS002\n0\n")
    assert len(rows("users")) == 2
    run("1\n1\nToyota Corolla\nA123\n59500\n60000\n1\n0\n")
    assert len(rows("cars")) == 1
    assert "Toyota Corolla" in run("2\n1\n0\n")
    assert "Иван Петров" in run("3\n2\n1\n1\n0\n")
    assert "Toyota Corolla" in run("3\n1\n2\nCorolla\n0\n")
    assert "Toyota Corolla" in run("3\n1\n2\nA123\n0\n")
    assert "Анна" in run("3\n2\n2\nAS002\n0\n")
    assert "Иван Петров" in run("3\n2\n2\nПетров\n0\n")
    assert "Записей не найдено" in run("3\n1\n1\n999\n0\n")
    run("4\n1\n1\nToyota Updated\nA123\n60000\n60000\n2\n0\n")
    assert rows("cars")[0][1:] == ("Toyota Updated", "A123", 60000, 60000, 2)
    assert "Требуют ТО: 1" in run("6\n0\n")
    run("4\n2\n2\nАнна Новая\nAS003\n0\n")
    assert rows("users")[1][1:] == ("Анна Новая", "AS003")
    assert "есть автомобили" in run("5\n2\n2\n0\n")
    assert len(rows("users")) == 2
    run("5\n1\n1\nнет\n0\n")
    assert len(rows("cars")) == 1
    run("1\n2\nДубликат\nAS003\n0\n")
    assert len(rows("users")) == 2
    run("1\n1\nBad\nB123\n0\n100\n999\n0\n")
    assert len(rows("cars")) == 1
    run("4\n1\n1\nIncomplete\n")  # EOF не сохраняет частичное изменение.
    assert rows("cars")[0][1] == "Toyota Updated"
    for commands in ["9\n0\n", "3\n1\n1\n2abc\n0\n",
                     "1\n2\n   \n0\n", "1\n1\nBad\nB1\n-1\n0\n"]:
        assert "Ошибка:" in run(commands)
    assert len(rows("cars")) == 1
    run("5\n1\n1\nда\n5\n2\n2\nда\n0\n")
    assert rows("cars") == []
    run("1\n2\nНовый\nAS004\n0\n")
    assert rows("users")[-1][0] == 3  # Удалённый ID не используется повторно.
    run("1\n1\nO'Brian\nB123\n0\n100\n3\n0\n")
    assert rows("cars")[0][0:2] == (2, "O'Brian")
    assert "O'Brian" in run("2\n1\n0\n")
print("CRUD, поиск, статистика, ограничения и сохранение между запусками проверены.")
