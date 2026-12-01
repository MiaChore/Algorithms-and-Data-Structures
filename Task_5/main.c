#include <stdbool.h>
#include <stdint.h>
#include <ctype.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef int32_t Number;

static bool readNumber(FILE *file, Number *value) {
    return fread(value, sizeof *value, 1, file) == 1;
}

static bool writeNumber(FILE *file, Number value) {
    return fwrite(&value, sizeof value, 1, file) == 1;
}

static bool seekNumber(FILE *file, long index) {
    return fseek(file, index * (long)sizeof(Number), SEEK_SET) == 0;
}

static bool selectionSort(FILE *file, long count) {
    for (long i = 0; i + 1 < count; i++) {
        Number first;
        if (!seekNumber(file, i) || !readNumber(file, &first)) return false;
        Number minimum = first;
        long minimumIndex = i;

        for (long j = i + 1; j < count; j++) {
            Number value;
            if (!readNumber(file, &value)) return false;
            if (value < minimum) {
                minimum = value;
                minimumIndex = j;
            }
        }
        if (minimumIndex != i) {
            if (!seekNumber(file, i) || !writeNumber(file, minimum) ||
                !seekNumber(file, minimumIndex) || !writeNumber(file, first)) return false;
        }
    }
    return fflush(file) == 0;
}

static bool mergeRuns(FILE *left, long nLeft, FILE *right, long nRight, FILE *out) {
    Number a = 0, b = 0;
    if (nLeft > 0 && !readNumber(left, &a)) return false;
    if (nRight > 0 && !readNumber(right, &b)) return false;
    while (nLeft > 0 || nRight > 0) {
        if (nRight == 0 || (nLeft > 0 && a <= b)) {
            if (!writeNumber(out, a)) return false;
            nLeft--;
            if (nLeft > 0 && !readNumber(left, &a)) return false;
        } else {
            if (!writeNumber(out, b)) return false;
            nRight--;
            if (nRight > 0 && !readNumber(right, &b)) return false;
        }
    }
    return true;
}

static long runLength(long remaining, long width) {
    return remaining < width ? remaining : width;
}

static bool mergeSort(FILE *mainTape, FILE *left, FILE *right, long count) {
    for (long width = 1; width < count; width *= 2) {
        if (!seekNumber(mainTape, 0) || !seekNumber(left, 0) || !seekNumber(right, 0)) return false;
        for (long i = 0; i < count; i++) {
            FILE *dest = (i / width) % 2 == 0 ? left : right;
            Number value;
            if (!readNumber(mainTape, &value) || !writeNumber(dest, value)) return false;
        }
        if (!seekNumber(mainTape, 0) || !seekNumber(left, 0) || !seekNumber(right, 0)) return false;
        long remaining = count;
        while (remaining > 0) {
            long nLeft = runLength(remaining, width);
            remaining -= nLeft;
            long nRight = runLength(remaining, width);
            remaining -= nRight;
            if (!mergeRuns(left, nLeft, right, nRight, mainTape)) return false;
        }
    }
    return fflush(mainTape) == 0;
}

static bool checkResults(FILE *first, FILE *second, long count) {
    if (!seekNumber(first, 0) || !seekNumber(second, 0)) return false;
    Number previous = 0;
    for (long i = 0; i < count; i++) {
        Number a, b;
        if (!readNumber(first, &a) || !readNumber(second, &b)) return false;
        if (a != b || (i > 0 && a < previous)) return false;
        previous = a;
    }
    return true;
}

int main(int argc, char *argv[]) {
    if (argc > 2) {
        puts("Запуск: program.exe [имя бинарного файла]");
        return 1;
    }
    FILE *source = argc == 2 ? fopen(argv[1], "rb") : tmpfile();
    if (source == NULL) {
        puts("Ошибка открытия исходного файла");
        return 1;
    }
    FILE *selection = NULL, *merge = NULL, *left = NULL, *right = NULL;
    int status = 1;
    if (argc == 1) {
        char input[64];
        long requested;
        const long limit = LONG_MAX / (long)sizeof(Number);
        while (true) {
            printf("Сколько чисел сгенерировать? ");
            fflush(stdout);
            if (!fgets(input, sizeof input, stdin)) goto cleanup;
            if (!strchr(input, '\n') && !feof(stdin)) {
                int ch;
                while ((ch = getchar()) != '\n' && ch != EOF) {}
            } else {
                char *end;
                requested = strtol(input, &end, 10);
                if (end != input) {
                    while (isspace((unsigned char)*end)) end++;
                    if (*end == '\0' && requested >= 0 && requested <= limit) break;
                }
            }
            printf("Введите целое число от 0 до %ld.\n", limit);
        }
        srand(1);
        for (long i = 0; i < requested; i++) {
            if (!writeNumber(source, rand() % 10001 - 5000)) goto ioError;
        }
    }
    if (fseek(source, 0, SEEK_END) != 0) goto ioError;
    long bytes = ftell(source);
    if (bytes < 0 || !seekNumber(source, 0)) goto ioError;
    if (bytes % (long)sizeof(Number) != 0) {
        puts("Ошибка: неполное 32-битное число в конце файла");
        goto cleanup;
    }
    long count = bytes / (long)sizeof(Number);
    FILE *snapshot = tmpfile();
    if (snapshot == NULL) goto ioError;
    for (long i = 0; i < count; i++) {
        Number value;
        if (!readNumber(source, &value) || !writeNumber(snapshot, value)) {
            fclose(snapshot);
            goto ioError;
        }
    }
    fclose(source);
    source = snapshot;
    if (!seekNumber(source, 0)) goto ioError;
    selection = fopen("selection.bin", "w+b");
    merge = fopen("merge.bin", "w+b");
    left = tmpfile();
    right = tmpfile();
    if (!selection || !merge || !left || !right) goto ioError;
    for (long i = 0; i < count; i++) {
        Number value;
        if (!readNumber(source, &value) || !writeNumber(selection, value) ||
            !writeNumber(merge, value)) goto ioError;
    }
    if (fflush(selection) != 0 || fflush(merge) != 0) goto ioError;

    clock_t start = clock();
    if (!selectionSort(selection, count)) goto ioError;
    clock_t middle = clock();
    if (!mergeSort(merge, left, right, count)) goto ioError;
    clock_t finish = clock();
    if (!checkResults(selection, merge, count)) {
        puts("Ошибка проверки результатов сортировки");
        goto cleanup;
    }
    printf("Чисел: %ld\n", count);
    printf("Сортировка выбором: %.3f с\n", (double)(middle - start) / CLOCKS_PER_SEC);
    printf("Трёхленточное слияние: %.3f с\n", (double)(finish - middle) / CLOCKS_PER_SEC);
    puts("Проверка пройдена. Результаты: selection.bin и merge.bin");
    status = 0;
    goto cleanup;

ioError:
    puts("Ошибка работы с файлом");
cleanup:
    fclose(source);
    if (selection && fclose(selection) != 0) status = 1;
    if (merge && fclose(merge) != 0) status = 1;
    if (left) fclose(left);
    if (right) fclose(right);
    return status;
}
