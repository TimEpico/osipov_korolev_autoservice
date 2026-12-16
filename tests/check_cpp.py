"""Проверка консольного меню в отдельном временном каталоге."""
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
binary = root / "build" / "autoservice"
with tempfile.TemporaryDirectory() as directory:
    folder = Path(directory)
    data = folder / "data.txt"
    backup = folder / "backup.txt"
    history = folder / "history.txt"

    def run(commands):
        return subprocess.run(
            [str(binary), directory], input=commands, text=True, encoding="utf-8",
            capture_output=True, check=True, timeout=10
        ).stdout

    assert "Автомобилей: 0" in run("6\n0\n")
    assert data.is_file() and "Ошибка:" in run("8\n0\n")
    demo = (root / "tests/demo-input.txt").read_text(encoding="utf-8")
    assert "Ошибка:" not in run(demo)
    stats = run("6\n0\n")
    for result in ["Автомобилей: 5", "Пользователей: 5", "Общий пробег: 150000", "Средний пробег: 30000"]:
        assert result in stats
    assert "Kia Rio" in run("3\n1\n1\n6\n0\n")
    assert "User 1" in run("3\n2\n2\nAS001\n0\n")
    assert "Toyota Camry" in run("3\n1\n2\nCamry\n0\n")
    assert "Записей не найдено" in run("3\n1\n1\n999\n0\n")
    run("7\n0\n")
    original = data.read_bytes()
    assert original == backup.read_bytes()
    for bad in ["9", "3\n1\n1\n2abc", "1\n2\n   ", "1\n1\nBad\nB1\n-1",
                "1\n2\nДубликат\nAS001", "1\n1\nBad\nB1\n0\n100\n999",
                "1\n1\nBad\nTEST001\n0\n100\n1", "5\n2\n1"]:
        assert "Ошибка:" in run(bad + "\n0\n")
    run("5\n1\n6\nнет\n4\n1\n6\nIncomplete\n")
    assert original == data.read_bytes()
    assert len(history.read_text().splitlines()) == 10
    run('4\n1\n6\nKia "Rio"\nTEST001\n16000\n15000\n2\n4\n2\n1\nИван Петров\nAS100\n0\n')
    assert 'Kia "Rio"' in run("2\n1\n0\n")
    assert "Требуют ТО: 1" in run("6\n0\n")
    assert "Иван Петров" in run("2\n2\n0\n")
    run("5\n1\n7\nда\n5\n2\n1\nда\n0\n")
    assert "Автомобилей: 4" in run("6\n0\n")
    changed = data.read_bytes()
    run("8\nнет\n0\n")
    assert data.read_bytes() == changed
    for broken in [original[:-8], original.replace(b"USER 2", b"USER 1"), b"bad\n"]:
        backup.write_bytes(broken)
        assert "Ошибка:" in run("8\n0\n")
        assert data.read_bytes() == changed
    backup.write_bytes(original)
    assert "Автомобилей: 5" in run("8\nда\n6\n0\n")
    assert "Общий пробег: 150000" in run("6\n0\n")
    assert data.read_bytes() == original
    lines = history.read_text().splitlines()
    assert all(re.fullmatch(r"\d{4}-\d\d-\d\d \d\d:\d\d:\d\d .+", line) for line in lines)
    assert [line[20:] for line in lines[-5:]] == [
        "UPDATE CAR 6", "UPDATE USER 1", "DELETE CAR 7", "DELETE USER 1", "RESTORE"]
    data.write_bytes(b"broken")
    assert "Ошибка:" in run("7\n0\n")
    assert data.read_bytes() == b"broken" and backup.read_bytes() == original
    run("8\nда\n0\n")
    assert data.read_bytes() == original
    run("5\n1\n10\nда\n0\n")
    assert "ID: 11" in run("1\n2\nНовый\nAS011\n0\n")
    run("8\nда\n0\n")
    assert "ID: 12" in run("1\n2\nНовый\nAS012\n0\n")
print("OK — 10 записей, CRUD, поиск, статистика, ID, перезапуск, журнал и восстановление.")
