#include <sqlite3.h>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

struct ServiceRecord {
    int id;
    int carId;
    std::string date;
    int mileage;
    std::string work;
    std::string parts;
    double cost;
};

struct Car {
    int id;
    std::string name;
    std::string plate;
    int mileage;
    int nextService;
    int ownerId;
};

struct User {
    int id;
    std::string name;
    std::string personnelNumber;
};

struct EndOfInput {};

std::string readText(const std::string& prompt) {
    std::cout << prompt;
    std::string text;
    if (!std::getline(std::cin, text)) throw EndOfInput{};
    const auto start = text.find_first_not_of(" \t\r");
    if (start == std::string::npos) throw std::runtime_error("Введите непустое значение.");
    return text.substr(start, text.find_last_not_of(" \t\r") - start + 1);
}

int readNumber(const std::string& prompt, int minimum = 0) {
    const std::string text = readText(prompt);
    std::istringstream input(text);
    int value;
    if (!(input >> value) || value < minimum)
        throw std::runtime_error("Введите целое число в допустимом диапазоне.");
    input >> std::ws;
    if (!input.eof()) throw std::runtime_error("Число содержит лишние символы.");
    return value;
}

using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

Statement prepare(sqlite3* db, const std::string& sql,
                  const std::vector<std::string>& values = {}) {
    sqlite3_stmt* raw = nullptr;
    const int result = sqlite3_prepare_v2(db, sql.c_str(), -1, &raw, nullptr);
    Statement statement(raw, sqlite3_finalize);
    if (result != SQLITE_OK) throw std::runtime_error(sqlite3_errmsg(db));
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (sqlite3_bind_text(raw, static_cast<int>(i + 1), values[i].c_str(),
                              -1, SQLITE_TRANSIENT) != SQLITE_OK)
            throw std::runtime_error(sqlite3_errmsg(db));
    }
    return statement;
}

void execute(sqlite3* db, const std::string& sql,
             const std::vector<std::string>& values = {}) {
    auto statement = prepare(db, sql, values);
    if (sqlite3_step(statement.get()) != SQLITE_DONE)
        throw std::runtime_error(sqlite3_errmsg(db));
}

std::string column(sqlite3_stmt* statement, int index) {
    return reinterpret_cast<const char*>(sqlite3_column_text(statement, index));
}

void load(sqlite3* db, std::vector<Car>& cars, std::vector<User>& users) {
    std::vector<Car> loadedCars;
    std::vector<User> loadedUsers;
    auto people = prepare(db, "SELECT id,name,personnel_number FROM users ORDER BY id");
    int status;
    while ((status = sqlite3_step(people.get())) == SQLITE_ROW) {
        loadedUsers.push_back({sqlite3_column_int(people.get(), 0),
                               column(people.get(), 1), column(people.get(), 2)});
    }
    if (status != SQLITE_DONE) throw std::runtime_error(sqlite3_errmsg(db));
    auto vehicles = prepare(db, "SELECT id,name,plate,mileage,next_service,owner_id FROM cars ORDER BY id");
    while ((status = sqlite3_step(vehicles.get())) == SQLITE_ROW) {
        loadedCars.push_back({sqlite3_column_int(vehicles.get(), 0),
                             column(vehicles.get(), 1), column(vehicles.get(), 2),
                             sqlite3_column_int(vehicles.get(), 3),
                             sqlite3_column_int(vehicles.get(), 4),
                             sqlite3_column_int(vehicles.get(), 5)});
    }
    if (status != SQLITE_DONE) throw std::runtime_error(sqlite3_errmsg(db));
    cars.swap(loadedCars);
    users.swap(loadedUsers);
}

void printCar(const Car& car) {
    std::cout << "ID: " << car.id << " | Автомобиль: " << car.name
              << " | Номер: " << car.plate << " | Пробег: " << car.mileage
              << " | Следующее ТО: " << car.nextService
              << " | ID владельца: " << car.ownerId << '\n';
    if (car.mileage >= car.nextService) std::cout << "Пора пройти ТО.\n";
    else std::cout << "До ТО осталось " << car.nextService - car.mileage << " км.\n";
}

void printUser(const User& user) {
    std::cout << "ID: " << user.id << " | Имя: " << user.name
              << " | Табельный номер: " << user.personnelNumber << '\n';
}

void manage(sqlite3* db) {
    std::vector<Car> cars;
    std::vector<User> users;
    std::vector<ServiceRecord> serviceRecords;
    while (true) {
        try {
            load(db, cars, users);
            const int action = readNumber(
                "\n1 — Добавить запись\n2 — Все записи\n3 — Найти запись\n"
                "4 — Изменить запись\n5 — Удалить запись\n6 — Статистика\n0 — Выход\nВыбор: ");
            if (action == 0) return;
            if (action > 6) throw std::runtime_error("Неизвестный пункт меню.");
            if (action == 6) {
                long long mileage = 0;
                int due = 0;
                for (const Car& car : cars) {
                    mileage += car.mileage;
                    if (car.mileage >= car.nextService) ++due;
                }
                std::cout << "Автомобилей: " << cars.size() << "\nПользователей: " << users.size()
                          << "\nТребуют ТО: " << due << "\nОбщий пробег: " << mileage
                          << "\nСредний пробег: "
                          << (cars.empty() ? 0.0 : static_cast<double>(mileage) / cars.size()) << '\n';
                continue;
            }
            const int type = readNumber("1 — Автомобили, 2 — Пользователи: ", 1);
            if (type > 2) throw std::runtime_error("Неизвестный тип записи.");
            const bool carType = type == 1;
            const std::string table = carType ? "cars" : "users";
            if (action == 2 || action == 3) {
                std::string query;
                int search = 0;
                if (action == 3) {
                    search = readNumber("1 — Точный ID, 2 — Поиск по тексту: ", 1);
                    if (search > 2) throw std::runtime_error("Неизвестный способ поиска.");
                    if (search == 1) query = std::to_string(readNumber("ID: ", 1));
                    else query = readText("Название, имя, госномер или табельный номер: ");
                }
                int count = 0;
                if (carType) {
                    for (const Car& car : cars) {
                        const bool match = search == 1 ? std::to_string(car.id) == query
                            : car.name.find(query) != std::string::npos ||
                              car.plate.find(query) != std::string::npos;
                        if (match) { printCar(car); ++count; }
                    }
                } else {
                    for (const User& user : users) {
                        const bool match = search == 1 ? std::to_string(user.id) == query
                            : user.name.find(query) != std::string::npos ||
                              user.personnelNumber.find(query) != std::string::npos;
                        if (match) { printUser(user); ++count; }
                    }
                }
                if (count == 0) std::cout << "Записей не найдено.\n";
                continue;
            }

            int id = 0;
            if (action == 4 || action == 5) {
                id = readNumber("ID записи: ", 1);
                const bool exists = carType
                    ? std::any_of(cars.begin(), cars.end(), [id](const Car& c) { return c.id == id; })
                    : std::any_of(users.begin(), users.end(), [id](const User& u) { return u.id == id; });
                if (!exists) throw std::runtime_error("Запись не найдена.");
            }
            if (action == 5) {
                if (!carType && std::any_of(cars.begin(), cars.end(),
                    [id](const Car& c) { return c.ownerId == id; }))
                    throw std::runtime_error("У пользователя есть автомобили. Сначала удалите их или смените владельца.");
                if (readText("Удалить запись? Введите да: ") == "да") {
                    execute(db, "DELETE FROM " + table + " WHERE id=?", {std::to_string(id)});
                    std::cout << "Запись удалена.\n";
                }
                continue;
            }
            std::vector<std::string> values;
            values.push_back(readText(carType ? "Марка и модель: " : "Имя пользователя: "));
            values.push_back(readText(carType ? "Госномер: " : "Табельный номер: "));
            if (carType) {
                values.push_back(std::to_string(readNumber("Пробег: ")));
                values.push_back(std::to_string(readNumber("Следующее ТО, км: ")));
                const int owner = readNumber("ID владельца: ", 1);
                if (std::none_of(users.begin(), users.end(),
                    [owner](const User& u) { return u.id == owner; }))
                    throw std::runtime_error("Владелец не найден. Сначала добавьте пользователя.");
                values.push_back(std::to_string(owner));
            }
            std::string sql;
            if (action == 1) {
                sql = carType ? "INSERT INTO cars(name,plate,mileage,next_service,owner_id) VALUES(?,?,?,?,?)"
                              : "INSERT INTO users(name,personnel_number) VALUES(?,?)";
            } else {
                sql = carType ? "UPDATE cars SET name=?,plate=?,mileage=?,next_service=?,owner_id=? WHERE id=?"
                              : "UPDATE users SET name=?,personnel_number=? WHERE id=?";
                values.push_back(std::to_string(id));
            }
            execute(db, sql, values);
            if (action == 1) std::cout << "Создана запись ID: " << sqlite3_last_insert_rowid(db) << '\n';
            else std::cout << "Запись изменена.\n";
        } catch (const EndOfInput&) {
            return;
        } catch (const std::exception& error) {
            std::cout << "Ошибка: " << error.what() << '\n';
        }
    }
}

int main(int argc, char** argv) {
    try {
        // build.sh передаёт абсолютный путь исходника, поэтому БД привязана к корню проекта.
        const auto root = std::filesystem::path(__FILE__).parent_path().parent_path().parent_path();
        const auto path = argc > 1 ? std::filesystem::path(argv[1]) : root / "autoservice.db";
        sqlite3* raw = nullptr;
        const int status = sqlite3_open(path.string().c_str(), &raw);
        std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db(raw, sqlite3_close);
        if (status != SQLITE_OK) throw std::runtime_error(raw ? sqlite3_errmsg(raw) : "Ошибка открытия БД.");
        sqlite3_busy_timeout(raw, 5000);
        execute(raw, "PRAGMA foreign_keys=ON");
        execute(raw, "CREATE TABLE IF NOT EXISTS users("
                     "id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL CHECK(length(trim(name))>0),"
                     "personnel_number TEXT NOT NULL UNIQUE CHECK(length(trim(personnel_number))>0))");
        execute(raw, "CREATE TABLE IF NOT EXISTS cars("
                     "id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL CHECK(length(trim(name))>0),"
                     "plate TEXT NOT NULL UNIQUE CHECK(length(trim(plate))>0),"
                     "mileage INTEGER NOT NULL CHECK(mileage>=0),"
                     "next_service INTEGER NOT NULL CHECK(next_service>=0),"
                     "owner_id INTEGER NOT NULL REFERENCES users(id) ON DELETE RESTRICT)");
               execute(raw,
                "CREATE TABLE IF NOT EXISTS service_records("
                "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                "car_id INTEGER NOT NULL,"
                "date TEXT NOT NULL,"
                "mileage INTEGER NOT NULL CHECK(mileage>=0),"
                "work TEXT NOT NULL CHECK(length(trim(work))>0),"
                "parts TEXT,"
                "cost REAL NOT NULL CHECK(cost>=0),"
                "FOREIGN KEY(car_id) REFERENCES cars(id) ON DELETE CASCADE)");
        std::cout << "AutoService — C++ и SQLite\nБаза данных: " << path << '\n';
        manage(raw);
    } catch (const std::exception& error) {
        std::cerr << "Ошибка запуска: " << error.what() << '\n';
        return 1;
    }
}
