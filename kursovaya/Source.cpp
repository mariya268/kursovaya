#include <libpq-fe.h>
#include <string>
#include <cmath>
#include <iostream>
#include <sstream>
#include <algorithm>
#include <iomanip>
#include <vector>

using namespace std;


string doubleToString(double value) {
    stringstream ss;
    ss << fixed << setprecision(6) << value;
    string result = ss.str();
    
    size_t pos = result.find(',');
    if (pos != string::npos) {
        result[pos] = '.';
    }
    return result;
}


PGresult* executeQuery(PGconn* conn, const string& query) {
    PGresult* res = PQexec(conn, query.c_str());
    if (PQresultStatus(res) != PGRES_TUPLES_OK) {
        std::cerr << "Ошибка выполнения запроса: " << PQerrorMessage(conn) << std::endl;
        PQclear(res);
        return nullptr;
    }
    return res;
}


void debugTable3p5(PGconn* conn) {
    string query = "SELECT m, ttr, i FROM table_3p5 ORDER BY m, ttr";
    PGresult* res = executeQuery(conn, query);
    if (res && PQntuples(res) > 0) {
        cout << "Данные в table_3p5:" << endl;
        for (int i = 0; i < PQntuples(res); i++) {
            cout << "m=" << PQgetvalue(res, i, 0)
                << ", ttr=" << PQgetvalue(res, i, 1)
                << ", i=" << PQgetvalue(res, i, 2) << endl;
        }
        PQclear(res);
    }
}


int getZ1FromDB(PGconn* conn, int m, double n1) {
    string n1_str = doubleToString(n1);
    string query = "SELECT z1 FROM table_3p3 WHERE m = " + to_string(m) +
        " AND " + n1_str + " BETWEEN n1min AND n1max";

    PGresult* res = executeQuery(conn, query);
    if (res == nullptr || PQntuples(res) == 0) {
        cout << "Не найдено подходящего z1 для m=" << m << " и n1=" << n1 << endl;
        cout << "Доступные значения для m=" << m << ":" << endl;

        string availableQuery = "SELECT z1, n1min, n1max FROM table_3p3 WHERE m = " + to_string(m);
        PGresult* availableRes = executeQuery(conn, availableQuery);
        if (availableRes) {
            for (int i = 0; i < PQntuples(availableRes); i++) {
                cout << "z1=" << PQgetvalue(availableRes, i, 0)
                    << " (n1min=" << PQgetvalue(availableRes, i, 1)
                    << ", n1max=" << PQgetvalue(availableRes, i, 2) << ")" << endl;
            }
            PQclear(availableRes);
        }

        if (res) PQclear(res);
        return -1;
    }

    int z1 = stoi(PQgetvalue(res, 0, 0));
    PQclear(res);
    return z1;
}


double getTpFromDB(PGconn* conn, int m) {
    string query = "SELECT tp FROM table_3p1 WHERE m = " + to_string(m);

    PGresult* res = executeQuery(conn, query);
    if (res == nullptr || PQntuples(res) == 0) {
        cout << "Не найдено tp для m=" << m << endl;
        if (res) PQclear(res);
        return -1;
    }

    double tp = stod(PQgetvalue(res, 0, 0));
    PQclear(res);
    return tp;
}


int getZpFromDB(PGconn* conn, double zppredv) {
    string zppredv_str = doubleToString(zppredv);
    string query = "SELECT zp FROM table_3p4 ORDER BY ABS(zp - " + zppredv_str + ") LIMIT 1";

    PGresult* res = executeQuery(conn, query);
    if (res == nullptr || PQntuples(res) == 0) {
        cout << "Не найдено подходящего zp для zppredv=" << zppredv << endl;
        if (res) PQclear(res);
        return -1;
    }

    int zp = stoi(PQgetvalue(res, 0, 0));
    PQclear(res);
    return zp;
}


double getLpFromDB(PGconn* conn, int zp, int& m, bool& moduleChanged) {
    string query = "SELECT lp, m FROM table_3p4 WHERE zp = " + to_string(zp) +
        " AND m = " + to_string(m);

    PGresult* res = executeQuery(conn, query);
    if (res == nullptr || PQntuples(res) == 0) {
        cout << "Не найдено lp для zp=" << zp << " и m=" << m << endl;

        string availableQuery = "SELECT DISTINCT m FROM table_3p4 WHERE zp = " + to_string(zp) + " ORDER BY m";
        PGresult* availableRes = executeQuery(conn, availableQuery);

        if (availableRes && PQntuples(availableRes) > 0) {
            cout << "Доступные модули для zp=" << zp << ":" << endl;
            vector<int> availableModules;
            for (int i = 0; i < PQntuples(availableRes); i++) {
                int availableM = stoi(PQgetvalue(availableRes, i, 0));
                availableModules.push_back(availableM);
                cout << availableM << " ";
            }
            cout << endl;

            cout << "Выберите новый модуль из доступных или введите 0 для ручного ввода lp: ";
            int newM;
            cin >> newM;

            if (newM != 0) {
                
                if (find(availableModules.begin(), availableModules.end(), newM) != availableModules.end()) {
                    m = newM;
                    moduleChanged = true;
                    cout << "Модуль изменен на m=" << m << endl;

                    PQclear(availableRes);
                    return getLpFromDB(conn, zp, m, moduleChanged);
                }
                else {
                    cout << "Выбранный модуль недоступен." << endl;
                }
            }
            PQclear(availableRes);
        }
        else {
            cout << "Нет доступных модулей для zp=" << zp << endl;
        }

        if (res) PQclear(res);
        return -1;
    }

    
    string lp_str = PQgetvalue(res, 0, 0);
    replace(lp_str.begin(), lp_str.end(), ',', '.');
    lp_str.erase(remove(lp_str.begin(), lp_str.end(), ' '), lp_str.end());

    double lp = stod(lp_str);
    PQclear(res);
    return lp;
}

double getIFromDB(PGconn* conn, int& m, bool ttrway, bool& moduleChanged) {
    string ttr_str = ttrway ? "1-21" : "1-7";

    string query = "SELECT i FROM table_3p5 WHERE m = " + to_string(m) +
        " AND ttr LIKE '%" + ttr_str + "%'";

    cout << "Выполняется запрос: " << query << endl;

    PGresult* res = executeQuery(conn, query);
    if (res == nullptr || PQntuples(res) == 0) {
        cout << "Не найдено i для m=" << m << " и ttr=" << ttr_str << endl;

        string availableQuery = "SELECT DISTINCT m FROM table_3p5 WHERE ttr LIKE '%" + ttr_str + "%' ORDER BY m";
        PGresult* availableRes = executeQuery(conn, availableQuery);

        if (availableRes && PQntuples(availableRes) > 0) {
            cout << "Доступные модули для ttr=" << ttr_str << ":" << endl;
            vector<int> availableModules;
            for (int i = 0; i < PQntuples(availableRes); i++) {
                int availableM = stoi(PQgetvalue(availableRes, i, 0));
                availableModules.push_back(availableM);
                cout << availableM << " ";
            }
            cout << endl;

            cout << "Выберите новый модуль из доступных или введите 0 для ручного ввода i: ";
            int newM;
            cin >> newM;

            if (newM != 0) {
                if (find(availableModules.begin(), availableModules.end(), newM) != availableModules.end()) {
                    m = newM;
                    moduleChanged = true;
                    cout << "Модуль изменен на m=" << m << endl;
                    PQclear(availableRes);
                    return getIFromDB(conn, m, ttrway, moduleChanged);
                }
                else {
                    cout << "Выбранный модуль недоступен." << endl;
                }
            }
            PQclear(availableRes);
        }
        else {
            cout << "Нет доступных модулей для данного типа троса." << endl;
        }

        if (res) PQclear(res);
        return -1;
    }

    
    cout << "Найдено записей: " << PQntuples(res) << endl;
    string i_str = PQgetvalue(res, 0, 0);
    cout << "Значение i из БД (строка): '" << i_str << "'" << endl;

    
    replace(i_str.begin(), i_str.end(), ',', '.');
    i_str.erase(remove(i_str.begin(), i_str.end(), ' '), i_str.end());

    cout << "Значение i после очистки: '" << i_str << "'" << endl;

    
    double i;
    try {
        
        stringstream ss(i_str);
        ss.imbue(locale("C")); 
        ss >> i;
       
    }
    catch (const exception& e) {
        cout << "Ошибка преобразования i: " << e.what() << endl;
        PQclear(res);
        return -1;
    }

    cout << "Значение i как double: " << fixed << setprecision(4) << i << endl;

    PQclear(res);

    if (i <= 0) {
        cout << "ВНИМАНИЕ: Найдено некорректное значение i=" << i << " в базе данных" << endl;
        return -1;
    }

    return i;
}

int main() {
    setlocale(LC_ALL, "ru");

    string conninfo = "host=localhost port=5432 dbname=kursovaya user=masha password=1456";

    PGconn* conn = PQconnectdb(conninfo.c_str());

    if (PQstatus(conn) != CONNECTION_OK) {
        cerr << "Ошибка подключения к PostgreSQL: " << PQerrorMessage(conn) << endl;
        PQfinish(conn);
        return 1;
    }

    cout << "Успешное подключение к PostgreSQL!" << endl;


    int m = 0;
    int z1 = 0;
    int z2 = 0;
    double u = 0;
    double n1 = 0;
    double n2 = 0;
    double amin = 0;
    double amax = 0;
    double apredv = 0;
    double a = 0;
    double tp = 0;
    int zp = 0;
    double zppredv = 0;
    double lp = 0;
    double L = 0;
    double D = 0;
    double what = 0;
    bool way = false;
    double t1 = 0;
    double n = 0;
    double f = 0;
    int b = 0;
    bool ttrway = false;
    double i = 0.9999;
    double c1 = 0;
    double d = 0;

    cout << "Вы открыли программу для расчёта наружного диаметра шкива" << endl;

    cout << "Определим число зубьев большего шкива по формуле z2 = z1 * u:" << endl;
    cout << "Введите n2 для расчёта передаточного числа u:" << endl;
    cin >> n2;
    cout << "Выберите n1 для расчёта передаточного числа u:" << endl;
    cin >> n1;
    cout << "Введите модуль передачи зубчатым ремнём m для расчёта z1:" << endl;
    cin >> m;

    int originalM = m; 

    z1 = getZ1FromDB(conn, m, n1);
    if (z1 == -1) {
        cout << "Введите z1 вручную: ";
        cin >> z1;
    }

    tp = getTpFromDB(conn, m);
    if (tp == -1) {
        cout << "Введите tp вручную: ";
        cin >> tp;
    }

    u = n1 / n2;
    z2 = z1 * u;
    cout << "z1 = " << z1 << endl;

    cout << "Определим расстояние между осями шкивов, a' :" << endl;

    amin = 0.5 * m * (z1 + z2) + 2 * m;
    amax = 2 * m * (z1 + z2);

    cout << "Выберите a' исходя из условия amin<=a'<=amax" << endl;
    cout << "amin = " << amin << endl << "amax = " << amax << endl;
    cin >> apredv;

    cout << "Определяем число зубьев ремня при принятом межосевом расстоянии a', zp' ..." << endl;

    zppredv = (2 * apredv) / tp + (z1 + z2) / 2 + ((z2 - z1) * (z2 - z1) * tp) / (40 * apredv);

   
    zp = getZpFromDB(conn, zppredv);
    if (zp == -1) {
        cout << "Введите zp вручную: ";
        cin >> zp;
    }

    
    bool moduleChanged = false;
    lp = getLpFromDB(conn, zp, m, moduleChanged);

    
    if (moduleChanged && m != originalM) {
        cout << "Модуль был изменен. Пересчитываем значения..." << endl;

        z1 = getZ1FromDB(conn, m, n1);
        if (z1 == -1) {
            cout << "Введите z1 вручную для m=" << m << ": ";
            cin >> z1;
        }

        tp = getTpFromDB(conn, m);
        if (tp == -1) {
            cout << "Введите tp вручную: ";
            cin >> tp;
        }

        u = n1 / n2;
        z2 = z1 * u;
        amin = 0.5 * m * (z1 + z2) + 2 * m;
        amax = 2 * m * (z1 + z2);

        cout << "Пересчитанные значения:" << endl;
        cout << "z1 = " << z1 << endl;
        cout << "z2 = " << z2 << endl;
        cout << "amin = " << amin << endl;
        cout << "amax = " << amax << endl;
    }

    if (lp == -1) {
        cout << "Введите lp вручную: ";
        cin >> lp;
    }

    cout << "Определяем длину ремня, Lp ..." << endl;
    cout << "Определение действительного межосевого расстояния передачи, a ..." << endl;

    L = lp - tp * (z1 + z2) / 2;
    D = m * (z2 - z1) / 2;

    a = (L + sqrt(L * L - 8 * D * D)) / 4;

    cout << "Определим наружный диаметр шкива, d :" << endl;
    cout << "Введите значение расстояния от впадины зуба ремня до оси металлического троса = " << endl;
    cin >> what;
    cout << "Для определения поправки на диаметр шкива, C1" << endl;
    cout << "Нам нужно определить рабочую нагрузку передаваемую ремнём, F" << endl;
    cout << "Выберите способ определения F:" << endl;
    cout << "0. По наибольшему крутящему моменту на валу меньшего шкива" << endl;
    cout << "1. По передаваемой мощности" << endl;
    cin >> way;

    if (!way)
    {
        cout << "Введите значение наибольшего крутящего момента на валу меньшего шкива, T1 = " << endl;
        cin >> t1;
        f = 2 * 1000 * t1 / (m * z1);
    }
    else
    {
        cout << "Введите значение передаваемой мощности, N = " << endl;
        cin >> n;
        f = 1.91 * pow(10, 7) * n / (z1 * n1 * m);
    }

    cout << "Введите значение ширины ремня, b = (мм)" << endl;
    cin >> b;
    cout << "Выберите тип троса ремня (ТТР):" << endl;
    cout << "0. 1x7" << endl << "1. 1x21" << endl;
    cin >> ttrway;
    cout << "Определяем коэффициент продольной податливости каркаса ремня, i ..." << endl;

    moduleChanged = false;
    i = getIFromDB(conn, m, ttrway, moduleChanged);

    if (moduleChanged) {
        cout << "Модуль был изменен при выборе i. Пересчитываем значения..." << endl;

        z1 = getZ1FromDB(conn, m, n1);
        if (z1 == -1) {
            cout << "Введите z1 вручную для m=" << m << ": ";
            cin >> z1;
        }

        tp = getTpFromDB(conn, m);
        if (tp == -1) {
            cout << "Введите tp вручную: ";
            cin >> tp;
        }

        u = n1 / n2;
        z2 = z1 * u;
        amin = 0.5 * m * (z1 + z2) + 2 * m;
        amax = 2 * m * (z1 + z2);

    
        zppredv = (2 * apredv) / tp + (z1 + z2) / 2 + ((z2 - z1) * (z2 - z1) * tp) / (40 * apredv);
        zp = getZpFromDB(conn, zppredv);
        if (zp == -1) {
            cout << "Введите zp вручную: ";
            cin >> zp;
        }

        bool lpModuleChanged = false;
        lp = getLpFromDB(conn, zp, m, lpModuleChanged);
        if (lp == -1) {
            cout << "Введите lp вручную: ";
            cin >> lp;
        }

        
        L = lp - tp * (z1 + z2) / 2;
        D = m * (z2 - z1) / 2;
        a = (L + sqrt(L * L - 8 * D * D)) / 4;

        
        if (way) {
            f = 2 * 1000 * t1 / (m * z1);
        }
        else {
            f = 1.91 * pow(10, 7) * n / (z1 * n1 * m);
        }

        cout << "Пересчитанные значения:" << endl;
        cout << "z1 = " << z1 << endl;
        cout << "z2 = " << z2 << endl;
    }

    if (i == -1) {
        cout << "Введите i вручную: ";
        cin >> i;
    }

    cout << "Расчёт поправки на диаметр шкива, C1 ..." << endl;
    c1 = 0.15 * f * i * z1 / b;

    cout << "Расчёт наружного диаметра шкива, d ..." << endl;
    d = m * z1 - 2 * what + c1;

    cout << "Результаты:" << endl;
    cout << "u = " << u << endl;
    cout << "z1 = " << z1 << endl;
    cout << "z2 = " << z2 << endl;
    cout << "a' = " << apredv << endl;
    cout << "Ненормализованное число зубьев при принятом межосевом расстоянии zp' = " << zppredv << endl;
    cout << "Нормализованное значение числа зубьев при принятом межосевом расстоянии zp = " << zp << endl;
    cout << "Длина ремня Lp = " << lp << endl;
    cout << "Параметр лямбда = " << L << endl;
    cout << "Параметр delta = " << D << endl;
    cout << "Действительное межосевое расстояние передачи a = " << a << endl;
    cout << "Рабочая нагрузка передаваемая ремнём F = " << f << endl;
    cout << "Коэффициент продольной податливости каркаса ремня i = " << i << endl;
    cout << "Поправка на диаметр шкива C1 = " << c1 << endl;
    cout << "Наружный диаметра шкива d = " << d << endl;

    PQfinish(conn);
    return 0;
}