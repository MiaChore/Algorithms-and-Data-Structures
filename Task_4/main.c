//Для отображения таблицы симметрично я подсмотрел решение в интернете
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <float.h>
#include <ctype.h>

#define maxCities 100
#define maxRoads 5000
#define nameSize 64

typedef struct {
    int to;
    int next;
    double capacity;
} Edge;

typedef struct {
    int cityCount;
    int roadCount;
    int edgeCount;

    char names[maxCities][nameSize];
    int head[maxCities];
    Edge edges[2 * maxRoads];
} Graph;

Graph graph;
bool loaded = false;

void skipInput(void) {
    int symbol;
    while ((symbol = getchar()) != '\n' && symbol != EOF) {}
}

int readLine(char text[], int size) {
    if (fgets(text, size, stdin) == NULL) {
        return -1;
    }

    char *end = strchr(text, '\n');

    if (end != NULL) {
        *end = '\0';
    } else {
        int next = getchar();
        if (next == EOF && ferror(stdin)) return -1;
        if (next != '\n' && next != EOF) {
            skipInput();
            printf("Ошибка: слишком длинный ввод\n");
            return 0;
        }
    }

    return 1;
}

bool readCityName(FILE *file, char name[]) {
    int symbol;
    do {
        symbol = fgetc(file);
    } while (isspace(symbol));

    int length = 0;
    while (symbol != EOF && !isspace(symbol)) {
        if (length == nameSize - 1 || symbol == '\0') {
            return false;
        } 
        name[length++] = (char)symbol;
        symbol = fgetc(file);
    }
    name[length] = '\0';
    return length > 0;
}

int findCity(const Graph *g, const char name[]) {
    for (int i = 0; i < g->cityCount; i++) {
        if (strcmp(g->names[i], name) == 0) {
            return i;
        }
    }

    return -1;
}

void addEdge(Graph *g, int from, int to, double capacity) {
    int index = g->edgeCount++;

    g->edges[index].to = to;
    g->edges[index].capacity = capacity;
    g->edges[index].next = g->head[from];

    g->head[from] = index;
}

void loadGraph(void) {
    char fileName[512];

    printf("Имя файла с дорогами: ");

    if (readLine(fileName, sizeof fileName) != 1) {
        return;
    }

    FILE *file = fopen(fileName, "r");

    if (file == NULL) {
        printf("Ошибка: невозможно открыть файл\n");
        return;
    }

    Graph temp;

    bool valid = fscanf(file, "%d%d", &temp.cityCount, &temp.roadCount) == 2;

    if (valid) {
        valid = temp.cityCount >= 1 && temp.cityCount <= maxCities && temp.roadCount >= 0 && temp.roadCount <= maxRoads;
    }

    temp.edgeCount = 0;

    for (int i = 0; valid && i < temp.cityCount; i++) {
        temp.head[i] = -1;

        if (!readCityName(file, temp.names[i])) {
            valid = false;
            break;
        }

        for (int j = 0; j < i; j++) {
            if (strcmp(temp.names[i], temp.names[j]) == 0) {
                valid = false;
            }
        }
    }

    for (int i = 0; valid && i < temp.roadCount; i++) {
        char fromName[nameSize];
        char toName[nameSize];
        double capacity;

        if (!readCityName(file, fromName) || !readCityName(file, toName) ||
            fscanf(file, "%lf", &capacity) != 1) {
            valid = false;
            break;
        }

        int from = findCity(&temp, fromName);
        int to = findCity(&temp, toName);

        if (from == -1 || to == -1 || !isfinite(capacity) || capacity < 0) {
            valid = false;
            break;
        }

        addEdge(&temp, from, to, capacity);
        addEdge(&temp, to, from, capacity);
    }

    if (valid) {
        char extra[2];

        if (fscanf(file, "%1s", extra) == 1) {
            valid = false;
        }
    }

    if (ferror(file)) {
        valid = false;
    }

    fclose(file);

    if (!valid) {
        printf("Ошибка: неверный формат графа или превышены ограничения\n");
        return;
    }

    graph = temp;
    loaded = true;

    printf("Граф загружен: городов %d, дорог %d\n", graph.cityCount, graph.roadCount);
}

int askCity(const char prompt[]) {
    char name[nameSize];

    while (true) {
        printf("%s", prompt);

        int status = readLine(name, sizeof name);

        if (status == -1) return -1;
        if (status == 0) continue;

        int city = findCity(&graph, name);

        if (city != -1) {
            return city;
        }

        printf("Ошибка: такого города нет в графе\n");
    }
}

void printCell(FILE *out, const char text[], int width) {
    int length = 0;

    for (int i = 0; text[i] != '\0'; i++) {
        if (((unsigned char)text[i] & 0xC0) != 0x80) {
            length++;
        }
    }

    fprintf(out, "%s", text);

    for (int i = length; i < width; i++) {
        fputc(' ', out);
    }

    fprintf(out, " | ");
}

void printStep(FILE *out, int step, int chosen, const double best[], const int parent[], const bool fixed[]) {
    fprintf(out, "\nШаг %d", step);

    if (chosen != -1) {
        fprintf(out, ", выбран город %s", graph.names[chosen]);
    }

    fputc('\n', out);

    printCell(out, "Город", 20);
    printCell(out, "Груз", 16);
    printCell(out, "Предшественник", 20);
    printCell(out, "Зафиксирован", 13);
    fputc('\n', out);

    for (int i = 0; i < graph.cityCount; i++) {
        char number[64];

        if (best[i] < 0) {
            strcpy(number, "-");
        } else if (best[i] == DBL_MAX) {
            strcpy(number, "INF");
        } else {
            snprintf(number, sizeof number, "%.15g", best[i]);
        }

        printCell(out, graph.names[i], 20);
        printCell(out, number, 16);
        printCell(out, parent[i] == -1 ? "-" : graph.names[parent[i]], 20);
        printCell(out, fixed[i] ? "да" : "нет", 13);

        fputc('\n', out);
    }
}

bool showStep(FILE *log, int step, int chosen, const double best[],
              const int parent[], const bool fixed[]) {
    printf("Нажмите Enter для показа шага %d: ", step);
    fflush(stdout);
    int symbol;
    do {
        symbol = getchar();
        if (symbol == EOF) return false;
    } while (symbol != '\n');

    printStep(stdout, step, chosen, best, parent, fixed);
    printStep(log, step, chosen, best, parent, fixed);
    if (fflush(log) == EOF || ferror(log)) {
        puts("Ошибка записи в progress.txt");
        return false;
    }
    return true;
}

bool dijkstra(int start, int finish, int parent[], FILE *log, double *capacity) {
    double best[maxCities];
    bool fixed[maxCities] = {false};

    for (int i = 0; i < graph.cityCount; i++) {
        best[i] = -1;
        parent[i] = -1;
    }

    best[start] = DBL_MAX;
    printf("\nПоиск: %s -> %s\n", graph.names[start], graph.names[finish]);
    fprintf(log, "\nПоиск: %s -> %s\n", graph.names[start], graph.names[finish]);
    if (!showStep(log, 0, -1, best, parent, fixed)) return false;

    for (int step = 1; step <= graph.cityCount; step++) {
        int current = -1;

        for (int i = 0; i < graph.cityCount; i++) {
            if (!fixed[i] && best[i] >= 0 && (current == -1 || best[i] > best[current])) {
                current = i;
            }
        }

        if (current == -1) {
            break;
        }

        fixed[current] = true;

        for (int edge = graph.head[current]; edge != -1; edge = graph.edges[edge].next) {
            int to = graph.edges[edge].to;

            if (fixed[to]) {
                continue;
            }

            double candidate = fmin(best[current], graph.edges[edge].capacity);

            if (candidate > best[to]) {
                best[to] = candidate;
                parent[to] = current;
            }
        }

        if (!showStep(log, step, current, best, parent, fixed)) return false;

        if (current == finish) {
            break;
        }
    }

    *capacity = best[finish];
    return true;
}

int restorePath(int finish, const int parent[], int path[]) {
    int count = 0;

    for (int city = finish; city != -1; city = parent[city]) {
        path[count++] = city;
    }

    for (int i = 0; i < count / 2; i++) {
        int temp = path[i];

        path[i] = path[count - 1 - i];
        path[count - 1 - i] = temp;
    }

    return count;
}

void searchRoute(int start, int via, int finish, FILE *log) {
    int parent1[maxCities];
    int parent2[maxCities];

    double first, second;
    if (!dijkstra(start, via, parent1, log, &first)) return;
    if (!dijkstra(via, finish, parent2, log, &second)) return;

    if (first < 0 || second < 0) {
        fputs("\nМаршрут через указанный промежуточный город отсутствует\n", log);
        printf("\nМаршрут через указанный промежуточный город отсутствует\n");
        return;
    }

    int path1[maxCities];
    int path2[maxCities];

    int count1 = restorePath(via, parent1, path1);
    int count2 = restorePath(finish, parent2, path2);

    FILE *outputs[] = {stdout, log};
    for (int k = 0; k < 2; k++) {
        FILE *out = outputs[k];
        fprintf(out, "\nМаршрут: ");

        for (int i = 0; i < count1; i++) {
            if (i > 0) fprintf(out, " -> ");
            fprintf(out, "%s", graph.names[path1[i]]);
        }

        for (int i = 1; i < count2; i++) {
            fprintf(out, " -> %s", graph.names[path2[i]]);
        }

        fputc('\n', out);

        if (start == via && via == finish) {
            fprintf(out, "Поездка не требуется: все три города совпадают\n");
        } else {
            fprintf(out, "Максимальный груз: %.15g\n", fmin(first, second));
        }
    }
}

void findRoute(void) {
    int start = askCity("Город отправления: ");
    if (start == -1) return;

    int via = askCity("Промежуточный город: ");
    if (via == -1) return;

    int finish = askCity("Город назначения: ");
    if (finish == -1) return;

    FILE *log = fopen("progress.txt", "a");
    if (log == NULL) {
        puts("Ошибка: невозможно открыть progress.txt");
        return;
    }
    fprintf(log, "\nЗапрос: %s -> %s -> %s\n", graph.names[start], graph.names[via], graph.names[finish]);
    searchRoute(start, via, finish, log);
    bool writeError = ferror(log) != 0;
    if (fclose(log) == EOF || writeError) puts("Не удалось полностью сохранить журнал");
}

void showRoads(void) {
    printf("\nГорода:\n");

    for (int i = 0; i < graph.cityCount; i++) {
        printf("%s\n", graph.names[i]);
    }

    printf("\nДороги и допустимая масса:\n");

    for (int i = 0; i < graph.edgeCount; i += 2) {
        printf("%s <-> %s: %.15g\n", graph.names[graph.edges[i + 1].to], graph.names[graph.edges[i].to], graph.edges[i].capacity);
    }
}

int main(void) {
    while (true) {
        printf("\n1 — Загрузить граф\n"
               "2 — Найти маршрут через промежуточный город\n"
               "3 — Показать города и дороги\n"
               "0 — Выйти\n"
               "Ваш выбор: ");

        int choice = getchar();

        if (choice == EOF) return 0;
        if (choice != '\n') skipInput();
        if (choice == '0') return 0;

        if (choice == '1') {
            loadGraph();
        } else if (choice == '2' || choice == '3') {
            if (!loaded) {
                printf("Сначала загрузите граф\n");
            } else if (choice == '2') {
                findRoute();
            } else {
                showRoads();
            }
        } else {
            printf("Выберите пункт от 0 до 3\n");
        }
    }
}
