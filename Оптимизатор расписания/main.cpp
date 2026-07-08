#include "rapidjson/document.h"
#include "rapidjson/istreamwrapper.h"
#include "rapidjson/error/en.h"
#include <iostream>
#include <fstream>
#include <vector>
#include <ctime>
#include <string>
#include <unordered_map>
#include <algorithm>//используем для оптимизации(можно заменить на пузыерк)
#include <chrono>
#include <iomanip>
#include <limits>
#include <cstdlib>
#include "rapidjson/istreamwrapper.h"
#include "rapidjson/error/en.h"
#include <chrono>

using namespace std;
using namespace rapidjson;

enum class JsonType {
    Unknown,
    Flights,
    AircraftTypes,
    Regulations
};

struct FlightData {
    string callSign;
    int type;//прилет вылет
    int plannedTime;//время
    string aircraftTypeName;
    string registrationNumber;
    string flightId;
    string runwayName;
    int wakeCategory;//тяжесть
};
struct AircraftTypeData {
    string icaoCodeLat;
    double wingSpan;
    double length;
    int wakeCategory;//турбулентность
};

struct SeparationValue {//категории
    int wc1;
    int wc2;
    int interval;
};

struct Individual {//индивидуал каждой особи полоса и штраф
    vector<int> assignment;
    double sumShtraf;

    Individual() : sumShtraf(0.0) {}
    Individual(int n) : assignment(n, 0), sumShtraf(0.0) {}
};
class JsonParser {//парсер
private:
    vector<FlightData> all_flights;
    vector<AircraftTypeData> all_aircraft_types;
    vector<SeparationValue> all_separations;
    JsonType file_type = JsonType::Unknown;
    bool flag_download = false;
    string errorMessage;

    int parseTimeToSeconds(const string& datetimeStr) {//функция перевода времени(нагло взята из интернета
        size_t tPos = datetimeStr.find('T');
        if (tPos == string::npos) return 0;
        string timePart = datetimeStr.substr(tPos + 1, 8);
        int hours = stoi(timePart.substr(0, 2));
        int minutes = stoi(timePart.substr(3, 2));
        int seconds = stoi(timePart.substr(6, 2));
        return hours * 3600 + minutes * 60 + seconds;
    }

    JsonType detectType(const Document& doc) {//фильтр на тип json
        if (doc.HasMember("Trips") and doc["Trips"].HasMember("$values")) {
            return JsonType::Flights;
        }
        if (doc.HasMember("AircraftTypes") and doc["AircraftTypes"].HasMember("$values")) {
            return JsonType::AircraftTypes;
        }
        if (doc.HasMember("RunwaysRegulations") and doc["RunwaysRegulations"].HasMember("$values")) {
            return JsonType::Regulations;
        }
        return JsonType::Unknown;
    }

    bool parseFlights(const Document& doc) {
        const Value& trips = doc["Trips"]["$values"];
        all_flights.clear();
        all_flights.reserve(trips.Size());

        for (SizeType i = 0; i < trips.Size(); i++) {
            const Value& trip = trips[i];
            FlightData flight;

            flight.callSign = trip.HasMember("CallSign") ? trip["CallSign"].GetString() : "";
            flight.type = trip.HasMember("Type") ? trip["Type"].GetInt() : 0;
            flight.aircraftTypeName = trip.HasMember("AircraftTypeName") ? trip["AircraftTypeName"].GetString() : "";
            flight.registrationNumber = trip.HasMember("RegistrationNumber") ? trip["RegistrationNumber"].GetString() : "";
            flight.flightId = trip.HasMember("FlightId") ? trip["FlightId"].GetString() : "";
            flight.runwayName = trip.HasMember("RunwayName") and trip["RunwayName"].IsString()
                ? trip["RunwayName"].GetString() : "";
            flight.wakeCategory = 0;
            flight.plannedTime = 0;

            if (flight.type == 0) {//0-прилет
                if (trip.HasMember("LDT") and trip["LDT"].HasMember("Target")) {
                    flight.plannedTime = parseTimeToSeconds(trip["LDT"]["Target"].GetString());
                }
            }
            else {
                if (trip.HasMember("TOT") and trip["TOT"].HasMember("Target")) {
                    flight.plannedTime = parseTimeToSeconds(trip["TOT"]["Target"].GetString());
                }
            }

            all_flights.push_back(flight);
        }
        return true;
    }

    bool parseAircraftTypes(const Document& doc) {
        const Value& values = doc["AircraftTypes"]["$values"];
        all_aircraft_types.clear();
        all_aircraft_types.reserve(values.Size());

        for (SizeType i = 0; i < values.Size(); i++) {
            const Value& item = values[i];
            AircraftTypeData type;

            type.icaoCodeLat = item.HasMember("IcaoCodeLat") ? item["IcaoCodeLat"].GetString() : "";
            type.wingSpan = item.HasMember("WingSpan") ? item["WingSpan"].GetDouble() : 0.0;
            type.length = item.HasMember("Length") ? item["Length"].GetDouble() : 0.0;
            type.wakeCategory = item.HasMember("WakeCategory") ? item["WakeCategory"].GetInt() : 0;

            all_aircraft_types.push_back(type);
        }
        return true;
    }

    bool parseRegulations(const Document& doc) {
        if (!doc.HasMember("RunwaysRegulations") || !doc["RunwaysRegulations"].HasMember("$values")) {
            return true;
        }

        const Value& regs = doc["RunwaysRegulations"]["$values"];

        for (SizeType i = 0; i < regs.Size(); i++) {
            const Value& reg = regs[i];
            if (!reg.HasMember("RunwaysInfo")) continue;

            const Value& runways = reg["RunwaysInfo"]["$values"];

            for (SizeType j = 0; j < runways.Size(); j++) {
                const Value& rw = runways[j];

                if (!rw.HasMember("RunwaySeparations")) continue;

                const Value& seps = rw["RunwaySeparations"]["$values"];

                for (SizeType k = 0; k < seps.Size(); k++) {
                    const Value& sep = seps[k];

                    if (!sep.HasMember("Separations")) continue;

                    const Value& intervals = sep["Separations"]["$values"];

                    for (SizeType l = 0; l < intervals.Size(); l++) {
                        const Value& item = intervals[l];

                        SeparationValue sv;
                        sv.wc1 = item["WakeCategory1"].GetInt();
                        sv.wc2 = item["WakeCategory2"].GetInt();

                        string intervalStr = item["Interval"].GetString();
                        int hours = stoi(intervalStr.substr(0, 2));
                        int minutes = stoi(intervalStr.substr(3, 2));
                        int seconds = stoi(intervalStr.substr(6, 2));
                        sv.interval = hours * 3600 + minutes * 60 + seconds;

                        all_separations.push_back(sv);
                    }
                }
            }
        }
        return true;
    }

    void assignCategories() {//строим массив
        unordered_map<string, int> categoryMap;
        for (const auto& type : all_aircraft_types) {
            categoryMap[type.icaoCodeLat] = type.wakeCategory;
        }
        for (auto& flight : all_flights) {
            auto it = categoryMap.find(flight.aircraftTypeName);
            if (it != categoryMap.end()) {
                flight.wakeCategory = it->second;
            }
        }
    }

public:
    bool loadFile(const string& filename) {
        all_flights.clear();
        all_aircraft_types.clear();
        all_separations.clear();
        flag_download = false;
        file_type = JsonType::Unknown;
        errorMessage.clear();

        ifstream file(filename);
        if (!file.is_open()) {
            errorMessage = "Не удалось открыть файл: " + filename;
            return false;
        }

        IStreamWrapper isw(file);
        Document doc;
        doc.ParseStream(isw);

        if (doc.HasParseError()) {
            errorMessage = "Ошибка парсинга JSON";
            return false;
        }

        file_type = detectType(doc);

        switch (file_type) {
        case JsonType::Flights:
            if (!parseFlights(doc)) return false;
            break;
        case JsonType::AircraftTypes:
            if (!parseAircraftTypes(doc)) return false;
            break;
        case JsonType::Regulations:
            if (!parseRegulations(doc)) return false;
            break;
        default:
            errorMessage = "Проверь название";
            return false;
        }
        if (!all_flights.empty() and !all_aircraft_types.empty()) {
            assignCategories();
        }

        flag_download = true;
        return true;
    }

    JsonType getType() const { return file_type; }
    bool isLoaded() const { return flag_download; }
    const string& getErrorMessage() const { return errorMessage; }
    int getFlightCount() const { return (int)all_flights.size(); }
    const vector<FlightData>& getFlights() const { return all_flights; }
    int getAircraftTypeCount() const { return (int)all_aircraft_types.size(); }
    const vector<AircraftTypeData>& getAircraftTypes() const { return all_aircraft_types; }
    const vector<SeparationValue>& getSeparations() const { return all_separations; }

    int findWakeCategory(const string& icaoCode) const {
        for (const auto& type : all_aircraft_types) {
            if (type.icaoCodeLat == icaoCode) {
                return type.wakeCategory;
            }
        }
        return 0;
    }

    int getSeparation(int wc1, int wc2) const {
        for (const auto& sep : all_separations) {
            if (sep.wc1 == wc1 and sep.wc2 == wc2) {
                return sep.interval;
            }
        }
        return 60;
    }
};
//генетический алгоритм добавить задержку цунами
class GeneticAlg {
private:
    int populationS = 300;
    int operation = 1000;
    double mutationRate = 0.08;
    double summation = 0.85;
    int Scount = 10;
    int numRunways = 2;
    vector<FlightData> flights;
    const JsonParser* parser;
    Individual besty;
    double bestFit = 1e9;
    double calculateShtraf(const Individual& ind) {
        double shtraf = 0.0;
        for (int r = 0; r < numRunways; r++) {
            vector<int> runwayFlights;
            for (int i = 0; i < flights.size(); i++) {
                if (ind.assignment[i] == r) {
                    runwayFlights.push_back(i);
                }
            }
            sort(runwayFlights.begin(), runwayFlights.end(), [this](int a, int b) {
                return flights[a].plannedTime < flights[b].plannedTime;
                });
            int atnow = 0;//нынешняя скопившаяся задержка
            for (int i = 1; i < runwayFlights.size(); i++) {
                int ind1 = runwayFlights[i];//текущий рейс
                int ind01 = runwayFlights[i - 1];//предыдущий рейс
                int typeind1 = flights[ind1].wakeCategory;//ищем категорию
                int typeind2 = flights[ind01].wakeCategory;
                int interval = (*parser).getSeparation(typeind2, typeind1);//находим минимальный интервал
                int zaderzka = (flights[ind01].plannedTime + interval + atnow) - flights[ind1].plannedTime;//проверяем 
                if (zaderzka > 0) {
                    atnow = zaderzka;//если задерэка больше 0 мы делаем скопившубся задержку равной нынешней(в расчете задержки учитывается предыдущая)
                    shtraf += zaderzka;//добавляем к штрафу новую задержку
                }
                else {
                    atnow = 0;
                }
            }
        }
        return shtraf;
    }
    Individual createIndividual() {
        Individual ind((int)flights.size());
        for (int i = 0; i < flights.size(); i++) {
            ind.assignment[i] = rand() % numRunways;
        }
        ind.sumShtraf = calculateShtraf(ind);
        return ind;
    }
    Individual Tournament(vector<Individual>& pop) {
        int ind1 = rand() % (int)pop.size();
        int ind2 = rand() % (int)pop.size();
        if (pop[ind1].sumShtraf < pop[ind2].sumShtraf) {
            return pop[ind1];
        }
        else {
            return pop[ind2];
        }
    }
    pair<Individual, Individual> crossover(const Individual& p1, const Individual& p2) {
        int n = (int)flights.size();
        Individual c1(n), c2(n);
        int point = rand() % (n - 2) + 1;
        for (int i = 0; i < n; i++) {
            if (i < point) {
                c1.assignment[i] = p1.assignment[i];
                c2.assignment[i] = p2.assignment[i];
            }
            else {
                c1.assignment[i] = p2.assignment[i];
                c2.assignment[i] = p1.assignment[i];
            }
        }
        c1.sumShtraf = calculateShtraf(c1);
        c2.sumShtraf = calculateShtraf(c2);
        return { c1, c2 };
    }
    void mutate(Individual& ind) {
        for (int i = 0; i < (int)flights.size(); i++) {
            if ((double)rand() / RAND_MAX < mutationRate) {
                ind.assignment[i] = rand() % numRunways;
            }
        }
        ind.sumShtraf = calculateShtraf(ind);
    }

public:
    GeneticAlg(const JsonParser* p) : parser(p) {
        flights = (*parser).getFlights();
        srand((unsigned int)time(NULL));
        besty.assignment.resize(flights.size());
    }
    Individual optimize() {
        cout << "Начало загрузки" << endl;
        vector<Individual> population;
        for (int i = 0; i < populationS; i++) {
            population.push_back(createIndividual());
        }
        cout << "кол-во поколений:" << operation << endl;
        for (int gen = 0; gen < operation; gen++) {
            sort(population.begin(), population.end(),
                [](const Individual& a, const Individual& b) {
                    return a.sumShtraf < b.sumShtraf;
                });
            if (population[0].sumShtraf < bestFit) {
                bestFit = population[0].sumShtraf;
                besty = population[0];
            }
            vector<Individual> newPopulation;
            for (int i = 0; i < Scount; i++) {
                newPopulation.push_back(population[i]);
            }
            while (newPopulation.size() < populationS) {
                Individual p1 = Tournament(population);
                Individual p2 = Tournament(population);
                if ((double)rand() / RAND_MAX < summation) {
                    auto children = crossover(p1, p2);
                    mutate(children.first);
                    mutate(children.second);
                    newPopulation.push_back(children.first);
                    if ((int)newPopulation.size() < populationS) {
                        newPopulation.push_back(children.second);
                    }
                }
                else {
                    mutate(p1);
                    mutate(p2);
                    newPopulation.push_back(p1);
                    if ((int)newPopulation.size() < populationS) {
                        newPopulation.push_back(p2);
                    }
                }
            }
            population = newPopulation;
            if (gen % 50 == 0) {
                cout << "Поколение " << gen << ": лучший штраф = " << bestFit << endl;
            }
        }
        cout << "Эволюция завершена!" << endl;
        return besty;
    }
    void printSchedule(const Individual& solution) {//вывод дипсика
        cout << "\n=== РАСПИСАНИЕ РЕЙСОВ ПО ВПП ===" << endl;

        for (int r = 0; r < numRunways; r++) {
            cout << "\n  ВПП " << r + 1 << ":" << endl;

            vector<int> runwayFlights;
            for (int i = 0; i < (int)flights.size(); i++) {
                if (solution.assignment[i] == r) {
                    runwayFlights.push_back(i);
                }
            }

            sort(runwayFlights.begin(), runwayFlights.end(),
                [this](int a, int b) {
                    return flights[a].plannedTime < flights[b].plannedTime;
                });

            if (runwayFlights.empty()) {
                cout << "    Нет рейсов" << endl;
                continue;
            }

            cout << "    " << "Рейс" << "\t\t" << "Тип" << "\t\t" << "План" << "\t\t" << "Факт" << "\t\t" << "Задержка" << endl;
            cout << "    " << "----" << "\t\t" << "----" << "\t\t" << "----" << "\t\t" << "----" << "\t\t" << "--------" << endl;

            int currentTime = 0;  // текущее время на ВПП (с учетом накопленных задержек)

            for (int i = 0; i < (int)runwayFlights.size(); i++) {
                int idx = runwayFlights[i];
                const FlightData& f = flights[idx];

                // Определяем интервал до предыдущего рейса
                int requiredInterval = 0;
                if (i > 0) {
                    int prevIdx = runwayFlights[i - 1];
                    int prevWc = flights[prevIdx].wakeCategory;
                    requiredInterval = (*parser).getSeparation(prevWc, f.wakeCategory);
                }

                // Если рейс запланирован ПОЗЖЕ текущего времени - перепрыгиваем (запас времени)
                if (f.plannedTime > currentTime) {
                    currentTime = f.plannedTime;
                }

                // Добавляем интервал
                currentTime += requiredInterval;

                // Фактическое время = currentTime
                int actualTime = currentTime;

                // Плановое время (часы, минуты, секунды)
                int planHours = f.plannedTime / 3600;
                int planMinutes = (f.plannedTime % 3600) / 60;
                int planSeconds = f.plannedTime % 60;

                // Фактическое время (часы, минуты, секунды)
                int actHours = actualTime / 3600;
                int actMinutes = (actualTime % 3600) / 60;
                int actSeconds = actualTime % 60;

                // Задержка
                int delay = actualTime - f.plannedTime;
                if (delay < 0) delay = 0;
                int delayHours = delay / 3600;
                int delayMinutes = (delay % 3600) / 60;
                int delaySeconds = delay % 60;

                string typeStr = (f.type == 0) ? "ПРИЛЕТ" : "ВЫЛЕТ";

                cout << "    " << f.callSign << "\t";
                cout << typeStr << "\t";
                cout << setfill('0') << setw(2) << planHours << ":"
                    << setfill('0') << setw(2) << planMinutes << ":"
                    << setfill('0') << setw(2) << planSeconds << "\t";
                cout << setfill('0') << setw(2) << actHours << ":"
                    << setfill('0') << setw(2) << actMinutes << ":"
                    << setfill('0') << setw(2) << actSeconds << "\t";
                cout << "+" << setfill('0') << setw(2) << delayHours << ":"
                    << setfill('0') << setw(2) << delayMinutes << ":"
                    << setfill('0') << setw(2) << delaySeconds << endl;
            }
        }
    }
};
//полный перебор с анализом следующего рейса
class SmartGreedyOptimizer {
private:
    vector<FlightData> flights;
    const JsonParser* parser;
    int numRunways = 2;
    struct RunwayState {//состояние Впп на момент
        int runwayId;
        int currentTime;//текущее время на ВПП
        vector<int> assignedFlights;//индексы рейсов

        RunwayState(int id) : runwayId(id), currentTime(0) {}
    };
public:
    SmartGreedyOptimizer(const JsonParser* p) : parser(p) {
        flights = parser->getFlights();
    }
    Individual optimize() {
        cout << "  Умный жадный алгоритм (с просмотром вперёд)..." << endl;
        vector<int> sortedFlights;//sort по времени
        for (int i = 0; i < (int)flights.size(); i++) {
            sortedFlights.push_back(i);
        }
        sort(sortedFlights.begin(), sortedFlights.end(),
            [this](int a, int b) {
                return flights[a].plannedTime < flights[b].plannedTime;
            });


        vector<RunwayState> runways;
        for (int r = 0; r < numRunways; r++) {
            runways.push_back(RunwayState(r));
        }

        for (int idx = 0; idx < (int)sortedFlights.size(); idx++) {//для каждого рейса лучший для поля вперед
            int flightIdx = sortedFlights[idx];

            int bestRunway = -1;
            double bestScore = 1e9;
            for (int r = 0; r < numRunways; r++) {
                RunwayState temp = runways[r];//rjgbz cjcnjzybz DGG
                int currentDelay = tryAssignFlight(flightIdx, temp);
                double futureScore = 0;
                if (idx + 1 < (int)sortedFlights.size()) {
                    int nextIdx = sortedFlights[idx + 1];
                    RunwayState temp2 = temp;
                    int nextDelay = tryAssignFlight(nextIdx, temp2);
                    bool hasAlternative = false;
                    for (int r2 = 0; r2 < numRunways; r2++) {
                        if (r2 == r) continue;
                        RunwayState temp3 = runways[r2];
                        int altDelay = tryAssignFlight(nextIdx, temp3);
                        if (altDelay < nextDelay) {
                            hasAlternative = true;
                            break;
                        }
                    }
                    if (nextDelay > 60 && hasAlternative) {
                        futureScore = nextDelay * 0.5;
                    }
                }
                double totalScore = currentDelay + futureScore;
                if (totalScore < bestScore) {
                    bestScore = totalScore;
                    bestRunway = r;
                }
            }
            runways[bestRunway].assignedFlights.push_back(flightIdx);
            runways[bestRunway].currentTime = max(
                runways[bestRunway].currentTime,
                flights[flightIdx].plannedTime
            ) + getRequiredInterval(flightIdx, runways[bestRunway]);
        }

        Individual result((int)flights.size());
        for (int r = 0; r < numRunways; r++) {
            for (int idx : runways[r].assignedFlights) {
                result.assignment[idx] = r;
            }
        }
        result.sumShtraf = calculateTotalDelay(result);

        return result;
    }
    void printStatistics(const Individual& solution) {
        cout << "\n=== СТАТИСТИКА (УМНЫЙ ЖАДНЫЙ) ===" << endl;

        vector<int> runwayCounts(numRunways, 0);
        for (int i = 0; i < (int)flights.size(); i++) {
            runwayCounts[solution.assignment[i]]++;
        }

        for (int r = 0; r < numRunways; r++) {
            cout << "  ВПП " << r + 1 << ": " << runwayCounts[r] << " рейсов" << endl;
        }

        cout << "  Общий штраф: " << solution.sumShtraf << " сек" << endl;
        cout << "  Средняя задержка: " << solution.sumShtraf / flights.size() << " сек" << endl;
        cout << "  Всего рейсов: " << flights.size() << endl;
    }

    void printSchedule(const Individual& solution) {
        cout << "\n=== РАСПИСАНИЕ РЕЙСОВ ПО ВПП (УМНЫЙ ЖАДНЫЙ) ===" << endl;

        for (int r = 0; r < numRunways; r++) {
            cout << "\n  ВПП " << r + 1 << ":" << endl;

            vector<int> runwayFlights;
            for (int i = 0; i < (int)flights.size(); i++) {
                if (solution.assignment[i] == r) {
                    runwayFlights.push_back(i);
                }
            }

            sort(runwayFlights.begin(), runwayFlights.end(),
                [this](int a, int b) {
                    return flights[a].plannedTime < flights[b].plannedTime;
                });

            if (runwayFlights.empty()) {
                cout << "    Нет рейсов" << endl;
                continue;
            }

            cout << "    " << "Рейс" << "\t\t" << "Тип" << "\t\t" << "План" << "\t\t" << "Факт" << "\t\t" << "Задержка" << endl;
            cout << "    " << "----" << "\t\t" << "----" << "\t\t" << "----" << "\t\t" << "----" << "\t\t" << "--------" << endl;

            int currentTime = 0;

            for (int i = 0; i < (int)runwayFlights.size(); i++) {
                int idx = runwayFlights[i];
                const FlightData& f = flights[idx];

                int requiredInterval = 0;
                if (i > 0) {
                    int prevIdx = runwayFlights[i - 1];
                    int prevWc = flights[prevIdx].wakeCategory;
                    requiredInterval = (*parser).getSeparation(prevWc, f.wakeCategory);
                }

                if (f.plannedTime > currentTime) {
                    currentTime = f.plannedTime;
                }

                currentTime += requiredInterval;
                int actualTime = currentTime;

                int planHours = f.plannedTime / 3600;
                int planMinutes = (f.plannedTime % 3600) / 60;
                int planSeconds = f.plannedTime % 60;

                int actHours = actualTime / 3600;
                int actMinutes = (actualTime % 3600) / 60;
                int actSeconds = actualTime % 60;

                int delay = actualTime - f.plannedTime;
                if (delay < 0) delay = 0;
                int delayHours = delay / 3600;
                int delayMinutes = (delay % 3600) / 60;
                int delaySeconds = delay % 60;

                string typeStr = (f.type == 0) ? "ПРИЛЕТ" : "ВЫЛЕТ";

                cout << "    " << f.callSign << "\t";
                cout << typeStr << "\t";
                cout << setfill('0') << setw(2) << planHours << ":"
                    << setfill('0') << setw(2) << planMinutes << ":"
                    << setfill('0') << setw(2) << planSeconds << "\t";
                cout << setfill('0') << setw(2) << actHours << ":"
                    << setfill('0') << setw(2) << actMinutes << ":"
                    << setfill('0') << setw(2) << actSeconds << "\t";
                cout << "+" << setfill('0') << setw(2) << delayHours << ":"
                    << setfill('0') << setw(2) << delayMinutes << ":"
                    << setfill('0') << setw(2) << delaySeconds << endl;
            }
        }
    }

private:
    int tryAssignFlight(int flightIdx, RunwayState& runway) {//возврат задержки(возврат)
        const FlightData& f = flights[flightIdx];

        int currentTime = max(runway.currentTime, f.plannedTime);

        if (!runway.assignedFlights.empty()) {
            int prevIdx = runway.assignedFlights.back();
            int prevWc = flights[prevIdx].wakeCategory;
            int currWc = f.wakeCategory;
            int interval = parser->getSeparation(prevWc, currWc);
            currentTime += interval;
        }

        return max(0, currentTime - f.plannedTime);
    }

    int getRequiredInterval(int flightIdx, const RunwayState& runway) {//интевал назад
        if (runway.assignedFlights.empty()) return 0;
        int prevIdx = runway.assignedFlights.back();
        int prevWc = flights[prevIdx].wakeCategory;
        int currWc = flights[flightIdx].wakeCategory;
        return parser->getSeparation(prevWc, currWc);
    }
    double calculateTotalDelay(const Individual& solution) {//сум задержки
        double totalDelay = 0.0;

        for (int r = 0; r < numRunways; r++) {
            vector<int> runwayFlights;
            for (int i = 0; i < (int)flights.size(); i++) {
                if (solution.assignment[i] == r) {
                    runwayFlights.push_back(i);
                }
            }

            sort(runwayFlights.begin(), runwayFlights.end(),
                [this](int a, int b) {
                    return flights[a].plannedTime < flights[b].plannedTime;
                });

            int currentTime = 0;
            for (int i = 0; i < (int)runwayFlights.size(); i++) {
                int idx = runwayFlights[i];
                const FlightData& f = flights[idx];

                if (f.plannedTime > currentTime) {
                    currentTime = f.plannedTime;
                }

                if (i > 0) {
                    int prevIdx = runwayFlights[i - 1];
                    int prevWc = flights[prevIdx].wakeCategory;
                    int interval = parser->getSeparation(prevWc, f.wakeCategory);
                    currentTime += interval;
                }

                int delay = currentTime - f.plannedTime;
                if (delay < 0) delay = 0;
                totalDelay += delay;
            }
        }

        return totalDelay;
    }
};
int main() {
    setlocale(LC_ALL, "Ru");

    cout << "========================================" << endl;
    cout << "  ОПТИМИЗАЦИЯ РАСПРЕДЕЛЕНИЯ РЕЙСОВ" << endl;
    cout << "  СРАВНЕНИЕ АЛГОРИТМОВ" << endl;
    cout << "========================================" << endl << endl;

    cout << "[1] Загрузка данных..." << endl;

    JsonParser flightParser;
    if (!flightParser.loadFile("data/URSS-70ВПО.json")) {
        cout << "[ОШИБКА] " << flightParser.getErrorMessage() << endl;
        return 1;
    }
    cout << "  Загружено рейсов: " << flightParser.getFlightCount() << endl;

    JsonParser typesParser;
    if (!typesParser.loadFile("data/aircraft-type-collection.json")) {
        cout << "[ОШИБКА] " << typesParser.getErrorMessage() << endl;
        return 1;
    }
    cout << "  Загружено типов ВС: " << typesParser.getAircraftTypeCount() << endl;

    JsonParser regParser;
    if (!regParser.loadFile("data/runway-separation-urss.json")) {
        cout << "[ОШИБКА] " << regParser.getErrorMessage() << endl;
        return 1;
    }
    cout << "  Загружено регламентов" << endl;

    cout << "\n[2] Запуск генетического алгоритма..." << endl;

    GeneticAlg genetic(&flightParser);

    auto startGen = chrono::high_resolution_clock::now();
    Individual bestGenetic = genetic.optimize();
    auto endGen = chrono::high_resolution_clock::now();

    auto durationGen = chrono::duration_cast<chrono::seconds>(endGen - startGen);
    cout << "\n  Время выполнения (ГА): " << durationGen.count() << " сек" << endl;

    // Вывод статистики генетического
    cout << "\n=== СТАТИСТИКА (ГЕНЕТИЧЕСКИЙ АЛГОРИТМ) ===" << endl;
    vector<int> runwayCountsGen(2, 0);
    for (int i = 0; i < (int)flightParser.getFlightCount(); i++) {
        runwayCountsGen[bestGenetic.assignment[i]]++;
    }
    for (int r = 0; r < 2; r++) {
        cout << "  ВПП " << r + 1 << ": " << runwayCountsGen[r] << " рейсов" << endl;
    }
    cout << "  Общий штраф: " << bestGenetic.sumShtraf << " сек" << endl;
    cout << "  Средняя задержка: " << bestGenetic.sumShtraf / flightParser.getFlightCount() << " сек" << endl;
    cout << "  Всего рейсов: " << flightParser.getFlightCount() << endl;

    genetic.printSchedule(bestGenetic);

    cout << "\n[3] Запуск умного жадного алгоритма..." << endl;

    SmartGreedyOptimizer smartGreedy(&flightParser);

    auto startSmart = chrono::high_resolution_clock::now();
    Individual bestSmart = smartGreedy.optimize();
    auto endSmart = chrono::high_resolution_clock::now();

    auto durationSmart = chrono::duration_cast<chrono::seconds>(endSmart - startSmart);
    cout << "\n  Время выполнения (умный жадный): " << durationSmart.count() << " сек" << endl;

    smartGreedy.printStatistics(bestSmart);
    smartGreedy.printSchedule(bestSmart);

    cout << "\n========================================" << endl;
    cout << "  СРАВНЕНИЕ РЕЗУЛЬТАТОВ" << endl;
    cout << "========================================" << endl;
    cout << "  Генетический алгоритм: " << bestGenetic.sumShtraf << " сек" << endl;
    cout << "  Умный жадный:         " << bestSmart.sumShtraf << " сек" << endl;

    if (bestGenetic.sumShtraf < bestSmart.sumShtraf) {
        cout << "  ✅ Генетический алгоритм ЛУЧШЕ на "
            << bestSmart.sumShtraf - bestGenetic.sumShtraf << " сек" << endl;
    }
    else if (bestSmart.sumShtraf < bestGenetic.sumShtraf) {
        cout << "  ✅ Умный жадный ЛУЧШЕ на "
            << bestGenetic.sumShtraf - bestSmart.sumShtraf << " сек" << endl;
    }
    else {
        cout << "  ➖ Результаты одинаковы" << endl;
    }

    cout << "\n  Генетический: " << durationGen.count() << " сек" << endl;
    cout << "  Умный жадный: " << durationSmart.count() << " сек" << endl;

    cout << "\n========================================" << endl;
    cout << "  ГОТОВО!" << endl;
    cout << "========================================" << endl;

    return 0;
}