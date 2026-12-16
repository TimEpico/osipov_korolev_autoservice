#include <fstream>
#include <iomanip>
#include <ctime>
#include <set>
#include <limits>
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <iostream>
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

namespace fs = std::filesystem;
struct Data {
    int nextId = 1;
    std::vector<Car> cars;
    std::vector<User> users;
    std::vector<ServiceRecord> services;
};

void require(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}

void validate(const Data& data) {
    std::set<int> ids, owners, cars;
    std::set<std::string> numbers, plates;
    auto checkId = [&](int id) {
        require(id > 0 && id < data.nextId && ids.insert(id).second, "Ошибка ID.");
    };
    auto filled = [](const std::string& s) { return s.find_first_not_of(" \r\t\n") != s.npos; };
    require(data.nextId > 0, "Неверный счётчик.");
    for (const auto& u : data.users) {
        checkId(u.id);
        require(filled(u.name) && filled(u.personnelNumber), "Пустые поля пользователя.");
        require(numbers.insert(u.personnelNumber).second, "Табельный номер занят.");
        owners.insert(u.id);
    }
    for (const auto& c : data.cars) {
        checkId(c.id);
        require(filled(c.name) && filled(c.plate) && c.mileage >= 0 && c.nextService >= 0,
                "Неверные данные автомобиля.");
        require(plates.insert(c.plate).second, "Госномер занят.");
        require(owners.count(c.ownerId), "Владелец не найден.");
        cars.insert(c.id);
    }
    for (const auto& s : data.services) {
        checkId(s.id);
        require(cars.count(s.carId) && filled(s.date) && filled(s.work) && s.mileage >= 0 &&
                s.cost >= 0 && std::isfinite(s.cost), "Неверная запись ТО.");
    }
}

void saveData(const fs::path& path, const Data& data) {
    validate(data);
    auto tmp = path;
    tmp += ".tmp";
    std::ofstream out(tmp);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out << "NEXT " << data.nextId << '\n';
    for (const auto& u : data.users)
        out << "USER " << u.id << ' ' << std::quoted(u.name) << ' ' << std::quoted(u.personnelNumber) << '\n';
    for (const auto& c : data.cars)
        out << "CAR " << c.id << ' ' << std::quoted(c.name) << ' ' << std::quoted(c.plate)
            << ' ' << c.mileage << ' ' << c.nextService << ' ' << c.ownerId << '\n';
    for (const auto& s : data.services)
        out << "SERVICE " << s.id << ' ' << s.carId << ' ' << std::quoted(s.date) << ' '
            << s.mileage << ' ' << std::quoted(s.work) << ' ' << std::quoted(s.parts)
            << ' ' << std::setprecision(17) << s.cost << '\n';
    out << "END " << data.users.size() + data.cars.size() + data.services.size() << '\n';
    out.close();
    fs::rename(tmp, path);
}

Data loadData(const fs::path& path) {
    std::ifstream in(path);
    require(in.is_open(), "Не удалось открыть " + path.string());
    Data data;
    std::string line;
    int number = 0;
    bool complete = false;
    while (std::getline(in, line)) {
        ++number;
        std::istringstream row(line);
        std::string tag;
        row >> tag;
        const auto error = "Ошибка формата в строке " + std::to_string(number);
        require(!complete, error);
        if (number == 1) {
            require(tag == "NEXT", error);
            row >> data.nextId;
        } else if (tag == "USER") {
            User u{};
            row >> u.id >> std::quoted(u.name) >> std::quoted(u.personnelNumber);
            data.users.push_back(u);
        } else if (tag == "CAR") {
            Car c{};
            row >> c.id >> std::quoted(c.name) >> std::quoted(c.plate)
                >> c.mileage >> c.nextService >> c.ownerId;
            data.cars.push_back(c);
        } else if (tag == "SERVICE") {
            ServiceRecord s{};
            row >> s.id >> s.carId >> std::quoted(s.date) >> s.mileage
                >> std::quoted(s.work) >> std::quoted(s.parts) >> s.cost;
            data.services.push_back(s);
        } else if (tag == "END") {
            size_t count = 0;
            row >> count;
            complete = count == data.users.size() + data.cars.size() + data.services.size();
        } else throw std::runtime_error(error);
        require(!row.fail() && (row >> std::ws).eof(), error);
    }
    require(!in.bad() && complete, "Файл неполный или нарушено количество записей.");
    validate(data);
    return data;
}

void logAction(const std::string& action) {
    std::ofstream log("history.txt", std::ios::app);
    const auto now = std::time(nullptr);
    auto local = std::localtime(&now);
    if (local) log << std::put_time(local, "%Y-%m-%d %H:%M:%S") << ' ' << action << '\n';
    log.close();
    if (!local || !log) std::cerr << "Внимание: не удалось записать history.txt.\n";
}

template<class T>
void change(std::vector<T>& records, int action, T value) {
    if (action == 1) {
        records.push_back(value);
        return;
    }
    auto it = std::find_if(records.begin(), records.end(), [&](const T& v) { return v.id == value.id; });
    require(it != records.end(), "Запись не найдена.");
    if (action == 5) records.erase(it);
    else *it = value;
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

void manage() {
    Data data;
    bool ready = false;
    try {
        if (!fs::exists("data.txt")) saveData("data.txt", data);
        data = loadData("data.txt");
        ready = true;
    } catch (const std::exception& e) {
        std::cout << "Ошибка: " << e.what() << " Доступны восстановление и выход.\n";
    }
    const auto& cars = data.cars;
    const auto& users = data.users;
    while (true) {
        try {
            const int action = readNumber(
                "\n1 — Добавить запись\n2 — Все записи\n3 — Найти запись\n"
                "4 — Изменить запись\n5 — Удалить запись\n6 — Статистика\n7 — Создать резервную копию\n"
                "8 — Восстановить из резервной копии\n0 — Выход\nВыбор: ");
            if (action == 0) return;
            if (action == 8) {
                Data restored = loadData("backup.txt");
                if (readText("Заменить текущие данные копией? Введите да: ") != "да") continue;
                restored.nextId = std::max(data.nextId, restored.nextId);
                saveData("data.txt", restored);
                data = std::move(restored);
                ready = true;
                logAction("RESTORE");
                std::cout << "Данные восстановлены.\n";
                continue;
            }
            require(ready, "Сначала восстановите базу (8).");
            if (action == 7) {
                saveData("backup.txt", data);
                std::cout << "Создана резервная копия backup.txt.\n";
                continue;
            }
            if (action > 8) throw std::runtime_error("Неизвестный пункт меню.");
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
                if (readText("Удалить запись? Введите да: ") != "да") continue;
            }
            Data updated = data;
            if (action == 1) {
                require(updated.nextId < std::numeric_limits<int>::max(), "Закончились ID.");
                id = updated.nextId++;
            }
            std::string name, number;
            if (action != 5) {
                name = readText(carType ? "Марка и модель: " : "Имя пользователя: ");
                number = readText(carType ? "Госномер: " : "Табельный номер: ");
            }
            if (carType) {
                Car car{id, name, number, 0, 0, 0};
                if (action != 5) {
                    car.mileage = readNumber("Пробег: ");
                    car.nextService = readNumber("Следующее ТО, км: ");
                    car.ownerId = readNumber("ID владельца: ", 1);
                } else {
                    auto& records = updated.services;
                    records.erase(std::remove_if(records.begin(), records.end(),
                        [id](const ServiceRecord& r) { return r.carId == id; }), records.end());
                }
                change(updated.cars, action, car);
            } else change(updated.users, action, User{id, name, number});
            saveData("data.txt", updated);
            if (carType && action == 5)
                for (const auto& r : data.services)
                    if (r.carId == id) logAction("DELETE SERVICE " + std::to_string(r.id));
            data = std::move(updated);
            std::string verb = action == 1 ? "ADD" : action == 4 ? "UPDATE" : "DELETE";
            logAction(verb + (carType ? " CAR " : " USER ") + std::to_string(id));
            if (action == 1) std::cout << "Создана запись ID: " << id << '\n';
            else std::cout << (action == 4 ? "Запись изменена.\n" : "Запись удалена.\n");
        } catch (const EndOfInput&) {
            return;
        } catch (const std::exception& error) {
            std::cout << "Ошибка: " << error.what() << '\n';
        }
    }
}

int main(int argc, char** argv) {
    try {
        if (argc > 1) fs::current_path(argv[1]);
        std::cout << "AutoService — папка данных: " << fs::current_path() << '\n';
        manage();
    } catch (const std::exception& error) {
        std::cerr << "Ошибка запуска: " << error.what() << '\n';
        return 1;
    }
}
