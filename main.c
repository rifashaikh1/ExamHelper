#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_FORMULAS 200
#define MAX_NOTES 200
#define NUM_SUBJECTS 4
#define MAX_UNITS 10
#define LINE_BUFFER_SIZE 1024

#define FORMULAS_FILE "formulas.txt"
#define NOTES_FILE "notes.txt"

struct Formula {
    int id;
    char subject[50];
    int unit;
    char topic[100];
    char expression[200];
    char explanation[300];
};

struct Note {
    int id;
    char subject[50];
    int unit;
    char topic[100];
    char category[30];
    char content[500];
};

static const char *SUBJECTS[NUM_SUBJECTS] = {
    "Basic Electrical Engineering",
    "C Programming",
    "Physics",
    "Engineering Mathematics - 1"
};

/* ---------- Utility & Input Helpers ---------- */

static void printSeparator(void) {
    printf("----------------------------------------------------------------------\n");
}

static void printHeader(const char *title) {
    printf("\n");
    printf("======================================================================\n");
    printf("  %s\n", title);
    printf("======================================================================\n");
}

static void sanitizeText(char *str) {
    char *ptr = str;
    while (*ptr != '\0') {
        if (*ptr == '\r' || *ptr == '\n' || *ptr == '\t') {
            *ptr = ' ';
        }
        ptr++;
    }
}

static void trimWhitespace(char *str) {
    size_t len = strlen(str);
    size_t start = 0;

    while (str[start] != '\0' && isspace((unsigned char)str[start])) {
        start++;
    }

    if (start > 0) {
        memmove(str, str + start, len - start + 1);
        len -= start;
    }

    while (len > 0 && isspace((unsigned char)str[len - 1])) {
        str[len - 1] = '\0';
        len--;
    }
}

static void readLine(const char *prompt, char *buffer, int size, int allowEmpty) {
    while (1) {
        printf("%s", prompt);
        if (fgets(buffer, size, stdin) == NULL) {
            clearerr(stdin);
            buffer[0] = '\0';
            if (allowEmpty) {
                return;
            }
            printf("Input error. Please try again.\n");
            continue;
        }

        if (strchr(buffer, '\n') == NULL) {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) {
            }
        }

        sanitizeText(buffer);
        trimWhitespace(buffer);

        if (!allowEmpty && buffer[0] == '\0') {
            printf("Input cannot be empty. Please try again.\n");
            continue;
        }
        return;
    }
}

static int readIntInRange(const char *prompt, int min, int max) {
    char buffer[64];
    char *endptr;
    long value;

    while (1) {
        readLine(prompt, buffer, (int)sizeof(buffer), 0);
        value = strtol(buffer, &endptr, 10);
        while (*endptr == ' ' || *endptr == '\t') {
            endptr++;
        }

        if (buffer[0] != '\0' && *endptr == '\0' && value >= min && value <= max) {
            return (int)value;
        }

        printf("Invalid input. Please enter a number between %d and %d.\n", min, max);
    }
}

static void pauseScreen(void) {
    char dummy[16];
    readLine("\nPress Enter to continue...", dummy, (int)sizeof(dummy), 1);
}

static int strContainsIgnoreCase(const char *text, const char *pattern) {
    if (pattern[0] == '\0') {
        return 1;
    }

    for (const char *t = text; *t != '\0'; t++) {
        const char *p1 = t;
        const char *p2 = pattern;
        while (*p1 != '\0' && *p2 != '\0' &&
               tolower((unsigned char)*p1) == tolower((unsigned char)*p2)) {
            p1++;
            p2++;
        }
        if (*p2 == '\0') {
            return 1;
        }
    }
    return 0;
}

static int selectSubject(int allowAll, const char *zeroLabel) {
    printf("\nSelect Subject:\n");
    if (allowAll) {
        printf("  0. %s\n", zeroLabel);
    }
    for (int i = 0; i < NUM_SUBJECTS; i++) {
        printf("  %d. %s\n", i + 1, SUBJECTS[i]);
    }
    if (!allowAll) {
        printf("  0. %s\n", zeroLabel);
    }
    return readIntInRange("Enter your choice: ", 0, NUM_SUBJECTS);
}

/* ---------- Display Helpers ---------- */

static void displayFormula(const struct Formula *f) {
    printSeparator();
    printf("ID         : %d\n", f->id);
    printf("Subject    : %s | Unit %d\n", f->subject, f->unit);
    printf("Formula    : %s\n", f->topic);
    printf("Expression : %s\n", f->expression);
    printf("Explanation: %s\n", f->explanation);
}

static void displayNote(const struct Note *n) {
    printSeparator();
    printf("ID      : %d\n", n->id);
    printf("Subject : %s | Unit %d\n", n->subject, n->unit);
    printf("Topic   : %s [%s]\n", n->topic, n->category);
    printf("Content : %s\n", n->content);
}

/* ---------- File Handling & Sample Data ---------- */

static int splitTabFields(char *line, char *fields[], int maxFields) {
    int count = 0;
    char *ptr = line;

    if (line[0] == '\0') {
        return 0;
    }

    fields[count++] = ptr;
    while (*ptr != '\0' && count < maxFields) {
        if (*ptr == '\t') {
            *ptr = '\0';
            fields[count++] = ptr + 1;
        }
        ptr++;
    }
    return count;
}

static void addFormulaRecord(
    struct Formula *formulas,
    int *count,
    int id,
    const char *subject,
    int unit,
    const char *topic,
    const char *expression,
    const char *explanation
) {
    if (*count >= MAX_FORMULAS) {
        return;
    }
    struct Formula *f = &formulas[*count];
    f->id = id;
    snprintf(f->subject, sizeof(f->subject), "%s", subject);
    f->unit = unit;
    snprintf(f->topic, sizeof(f->topic), "%s", topic);
    snprintf(f->expression, sizeof(f->expression), "%s", expression);
    snprintf(f->explanation, sizeof(f->explanation), "%s", explanation);
    (*count)++;
}

static void addNoteRecord(
    struct Note *notes,
    int *count,
    int id,
    const char *subject,
    int unit,
    const char *topic,
    const char *category,
    const char *content
) {
    if (*count >= MAX_NOTES) {
        return;
    }
    struct Note *n = &notes[*count];
    n->id = id;
    snprintf(n->subject, sizeof(n->subject), "%s", subject);
    n->unit = unit;
    snprintf(n->topic, sizeof(n->topic), "%s", topic);
    snprintf(n->category, sizeof(n->category), "%s", category);
    snprintf(n->content, sizeof(n->content), "%s", content);
    (*count)++;
}

static void loadSampleFormulas(struct Formula *formulas, int *count) {
    *count = 0;

    /* Basic Electrical Engineering */
    addFormulaRecord(formulas, count, 1, SUBJECTS[0], 1,
        "Ohm's Law",
        "V = I * R",
        "Voltage across a conductor is directly proportional to current and resistance at constant temperature.");
    addFormulaRecord(formulas, count, 2, SUBJECTS[0], 1,
        "Electrical Power Formula",
        "P = V * I = I^2 * R = V^2 / R",
        "Electric power is the rate of electrical energy transfer in a circuit (measured in Watts).");
    addFormulaRecord(formulas, count, 3, SUBJECTS[0], 2,
        "Kirchhoff's Current Law (KCL) & Voltage Law (KVL)",
        "Sum(I_in) = Sum(I_out)  |  Sum(V_loop) = 0",
        "KCL: algebraic sum of currents at a node is zero. KVL: algebraic sum of voltages in a closed loop is zero.");
    addFormulaRecord(formulas, count, 4, SUBJECTS[0], 2,
        "Electrical Energy",
        "E = P * t = V * I * t",
        "Total electrical energy consumed over time t (in Joules or kWh).");

    /* C Programming */
    addFormulaRecord(formulas, count, 5, SUBJECTS[1], 1,
        "Arithmetic Operators",
        "+ (Add), - (Sub), * (Mul), / (Div), % (Modulus)",
        "Standard binary operators for numeric calculations; % returns integer division remainder.");
    addFormulaRecord(formulas, count, 6, SUBJECTS[1], 2,
        "Loop Syntax (for, while, do-while)",
        "for(init; cond; upd) { }  |  while(cond) { }  |  do { } while(cond);",
        "Control structures to repeat a block of code while a condition remains true.");
    addFormulaRecord(formulas, count, 7, SUBJECTS[1], 3,
        "Array Declaration & Indexing",
        "type arr[N];  /* valid indices: 0 to N-1 */",
        "Stores N elements of the same data type in contiguous memory locations.");
    addFormulaRecord(formulas, count, 8, SUBJECTS[1], 4,
        "Pointer Basics",
        "int *p = &x;  /* & gets address, * dereferences value */",
        "A pointer variable stores the memory address of another variable.");

    /* Physics */
    addFormulaRecord(formulas, count, 9, SUBJECTS[2], 1,
        "Newton's Second Law of Motion",
        "F = m * a",
        "Net force acting on an object equals its mass multiplied by its acceleration.");
    addFormulaRecord(formulas, count, 10, SUBJECTS[2], 1,
        "Equations of Motion (Constant Acceleration)",
        "v = u + a*t  |  s = u*t + 0.5*a*t^2  |  v^2 = u^2 + 2*a*s",
        "Relates initial velocity (u), final velocity (v), acceleration (a), time (t), and displacement (s).");
    addFormulaRecord(formulas, count, 11, SUBJECTS[2], 2,
        "Work-Energy Theorem",
        "W_net = Delta KE = 0.5 * m * v^2 - 0.5 * m * u^2",
        "Net work done by all forces acting on a body equals the change in its kinetic energy.");
    addFormulaRecord(formulas, count, 12, SUBJECTS[2], 3,
        "Wave Equation",
        "v = f * lambda  |  y(x,t) = A * sin(k*x - w*t)",
        "Wave speed equals frequency times wavelength; sinusoidal form describes displacement in space and time.");

    /* Engineering Mathematics - 1 */
    addFormulaRecord(formulas, count, 13, SUBJECTS[3], 1,
        "Power Rule of Differentiation",
        "d/dx(x^n) = n * x^(n-1)",
        "Multiply the power by the coefficient and reduce the exponent by one.");
    addFormulaRecord(formulas, count, 14, SUBJECTS[3], 1,
        "Product Rule of Differentiation",
        "d/dx(u * v) = u * (dv/dx) + v * (du/dx)",
        "Derivative of a product equals first function times derivative of second plus second times derivative of first.");
    addFormulaRecord(formulas, count, 15, SUBJECTS[3], 2,
        "Basic Integration Formulas",
        "Integral(x^n dx) = x^(n+1)/(n+1) + C  (n != -1)  |  Integral(1/x dx) = ln|x| + C",
        "Antiderivative rules for power functions and reciprocals with integration constant C.");
    addFormulaRecord(formulas, count, 16, SUBJECTS[3], 3,
        "Standard Limits",
        "lim(x->0) sin(x)/x = 1  |  lim(x->0) (1 + x)^(1/x) = e",
        "Fundamental trigonometric and exponential limits used in calculus derivations.");
    addFormulaRecord(formulas, count, 17, SUBJECTS[3], 4,
        "Matrix Determinant (2x2) & Inverse",
        "det(A) = a*d - b*c  |  A^(-1) = (1/det(A)) * [d, -b; -c, a]",
        "A 2x2 matrix is invertible if and only if its determinant is non-zero.");
}

static void loadSampleNotes(struct Note *notes, int *count) {
    *count = 0;

    /* Basic Electrical Engineering */
    addNoteRecord(notes, count, 1, SUBJECTS[0], 1,
        "Ohmic vs Non-Ohmic Conductors", "Definition",
        "Ohmic conductors obey Ohm's law with a linear V-I graph (e.g., copper). Non-ohmic devices have nonlinear V-I curves (e.g., diodes).");
    addNoteRecord(notes, count, 2, SUBJECTS[0], 2,
        "Kirchhoff's Laws Quick Summary", "Summary",
        "KCL is based on conservation of charge at a junction. KVL is based on conservation of energy around any closed circuit loop.");

    /* C Programming */
    addNoteRecord(notes, count, 3, SUBJECTS[1], 1,
        "Operator Precedence Note", "Summary",
        "Arithmetic precedence order: *, /, % are evaluated before + and -. Use parentheses to make complex expressions clear.");
    addNoteRecord(notes, count, 4, SUBJECTS[1], 3,
        "Array Concepts", "Definition",
        "An array name acts as a constant pointer to its first element (&arr[0]). Always check bounds (0 to N-1) to avoid undefined behavior.");
    addNoteRecord(notes, count, 5, SUBJECTS[1], 4,
        "Pointer Basics & Null Pointers", "Summary",
        "Always initialize pointers before dereferencing. Set unused pointers to NULL to prevent dangling pointer bugs.");

    /* Physics */
    addNoteRecord(notes, count, 6, SUBJECTS[2], 1,
        "Newton's Three Laws", "Summary",
        "1st Law: Inertia. 2nd Law: F = m*a. 3rd Law: Every action has an equal and opposite reaction on different bodies.");
    addNoteRecord(notes, count, 7, SUBJECTS[2], 2,
        "Conservative Forces & Energy", "Definition",
        "A force is conservative if work done is path-independent (e.g., gravity). Total mechanical energy (KE + PE) stays constant.");
    addNoteRecord(notes, count, 8, SUBJECTS[2], 3,
        "Transverse vs Longitudinal Waves", "Definition",
        "In transverse waves particles vibrate perpendicular to propagation (light). In longitudinal waves they vibrate parallel (sound).");

    /* Engineering Mathematics - 1 */
    addNoteRecord(notes, count, 9, SUBJECTS[3], 1,
        "Differentiation & Continuity", "Summary",
        "Every differentiable function is continuous, but a continuous function is not necessarily differentiable (e.g., |x| at x = 0).");
    addNoteRecord(notes, count, 10, SUBJECTS[3], 2,
        "Definite vs Indefinite Integral", "Definition",
        "Indefinite integrals represent a family of functions (+ C). Definite integrals compute signed area between limits [a, b].");
    addNoteRecord(notes, count, 11, SUBJECTS[3], 4,
        "Matrices & Rank Summary", "Summary",
        "The rank of a matrix is the maximum number of linearly independent rows or columns. Singular matrices have determinant 0.");
}

static int saveAllFormulas(const struct Formula *formulas, int count) {
    FILE *fp = fopen(FORMULAS_FILE, "w");
    if (fp == NULL) {
        return 0;
    }

    for (int i = 0; i < count; i++) {
        fprintf(fp, "%d\t%s\t%d\t%s\t%s\t%s\n",
                formulas[i].id,
                formulas[i].subject,
                formulas[i].unit,
                formulas[i].topic,
                formulas[i].expression,
                formulas[i].explanation);
    }

    fclose(fp);
    return 1;
}

static int saveAllNotes(const struct Note *notes, int count) {
    FILE *fp = fopen(NOTES_FILE, "w");
    if (fp == NULL) {
        return 0;
    }

    for (int i = 0; i < count; i++) {
        fprintf(fp, "%d\t%s\t%d\t%s\t%s\t%s\n",
                notes[i].id,
                notes[i].subject,
                notes[i].unit,
                notes[i].topic,
                notes[i].category,
                notes[i].content);
    }

    fclose(fp);
    return 1;
}

static int loadFormulasFromFile(struct Formula *formulas, int *count) {
    FILE *fp = fopen(FORMULAS_FILE, "r");
    char line[LINE_BUFFER_SIZE];

    if (fp == NULL) {
        return 0;
    }

    *count = 0;
    while (fgets(line, (int)sizeof(line), fp) != NULL && *count < MAX_FORMULAS) {
        char *fields[6];
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[len - 1] = '\0';
            len--;
        }

        if (splitTabFields(line, fields, 6) == 6) {
            int id = atoi(fields[0]);
            int unit = atoi(fields[2]);
            if (id > 0 && unit > 0) {
                addFormulaRecord(formulas, count, id, fields[1], unit,
                                 fields[3], fields[4], fields[5]);
            }
        }
    }

    fclose(fp);
    return (*count > 0);
}

static int loadNotesFromFile(struct Note *notes, int *count) {
    FILE *fp = fopen(NOTES_FILE, "r");
    char line[LINE_BUFFER_SIZE];

    if (fp == NULL) {
        return 0;
    }

    *count = 0;
    while (fgets(line, (int)sizeof(line), fp) != NULL && *count < MAX_NOTES) {
        char *fields[6];
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[len - 1] = '\0';
            len--;
        }

        if (splitTabFields(line, fields, 6) == 6) {
            int id = atoi(fields[0]);
            int unit = atoi(fields[2]);
            if (id > 0 && unit > 0) {
                addNoteRecord(notes, count, id, fields[1], unit,
                              fields[3], fields[4], fields[5]);
            }
        }
    }

    fclose(fp);
    return (*count > 0);
}

static void initializeRepository(
    struct Formula *formulas,
    int *formulaCount,
    struct Note *notes,
    int *noteCount
) {
    if (!loadFormulasFromFile(formulas, formulaCount)) {
        loadSampleFormulas(formulas, formulaCount);
        saveAllFormulas(formulas, *formulaCount);
    }

    if (!loadNotesFromFile(notes, noteCount)) {
        loadSampleNotes(notes, noteCount);
        saveAllNotes(notes, *noteCount);
    }
}

/* ---------- Core Features ---------- */

static void viewAllSubjects(
    const struct Formula *formulas,
    int formulaCount,
    const struct Note *notes,
    int noteCount
) {
    int subjectChoice;
    int unitFilter;

    printHeader("VIEW ALL SUBJECTS & UNITS");
    for (int i = 0; i < NUM_SUBJECTS; i++) {
        int fCount = 0;
        int nCount = 0;
        for (int j = 0; j < formulaCount; j++) {
            if (strcmp(formulas[j].subject, SUBJECTS[i]) == 0) {
                fCount++;
            }
        }
        for (int j = 0; j < noteCount; j++) {
            if (strcmp(notes[j].subject, SUBJECTS[i]) == 0) {
                nCount++;
            }
        }
        printf("  %d. %-30s (%d formulas, %d notes)\n",
               i + 1, SUBJECTS[i], fCount, nCount);
    }
    printf("  0. Back to Main Menu\n");

    subjectChoice = readIntInRange("\nSelect a subject to browse (0-4): ", 0, NUM_SUBJECTS);
    if (subjectChoice == 0) {
        return;
    }

    const char *selectedSubject = SUBJECTS[subjectChoice - 1];
    unitFilter = readIntInRange("Enter Unit number to view (0 for All Units, 1-10): ", 0, MAX_UNITS);

    printHeader(selectedSubject);

    printf("\n[Formulas]\n");
    int foundFormulas = 0;
    for (int i = 0; i < formulaCount; i++) {
        if (strcmp(formulas[i].subject, selectedSubject) == 0 &&
            (unitFilter == 0 || formulas[i].unit == unitFilter)) {
            displayFormula(&formulas[i]);
            foundFormulas++;
        }
    }
    if (foundFormulas == 0) {
        printf("No formulas found for this selection.\n");
    }

    printf("\n[Revision Notes & Definitions]\n");
    int foundNotes = 0;
    for (int i = 0; i < noteCount; i++) {
        if (strcmp(notes[i].subject, selectedSubject) == 0 &&
            (unitFilter == 0 || notes[i].unit == unitFilter)) {
            displayNote(&notes[i]);
            foundNotes++;
        }
    }
    if (foundNotes == 0) {
        printf("No notes found for this selection.\n");
    }

    pauseScreen();
}

static void displayRelatedFormulas(
    const struct Formula *formulas,
    int formulaCount,
    const int *matchedIndices,
    int matchCount
) {
    int shownRelated = 0;
    int printedHeader = 0;

    if (matchCount == 0) {
        return;
    }

    for (int i = 0; i < formulaCount && shownRelated < 3; i++) {
        int alreadyMatched = 0;
        for (int m = 0; m < matchCount; m++) {
            if (matchedIndices[m] == i) {
                alreadyMatched = 1;
                break;
            }
        }
        if (alreadyMatched) {
            continue;
        }

        int isRelated = 0;
        for (int m = 0; m < matchCount; m++) {
            const struct Formula *matched = &formulas[matchedIndices[m]];
            if (strcmp(formulas[i].subject, matched->subject) == 0 &&
                formulas[i].unit == matched->unit) {
                isRelated = 1;
                break;
            }
        }

        if (isRelated) {
            if (!printedHeader) {
                printf("\n================ RELATED FORMULAS (SAME SUBJECT & UNIT) ================\n");
                printedHeader = 1;
            }
            displayFormula(&formulas[i]);
            shownRelated++;
        }
    }

    /* If none in the exact same unit, suggest formulas from the same subject */
    if (shownRelated == 0) {
        for (int i = 0; i < formulaCount && shownRelated < 3; i++) {
            int alreadyMatched = 0;
            for (int m = 0; m < matchCount; m++) {
                if (matchedIndices[m] == i) {
                    alreadyMatched = 1;
                    break;
                }
            }
            if (alreadyMatched) {
                continue;
            }

            for (int m = 0; m < matchCount; m++) {
                if (strcmp(formulas[i].subject, formulas[matchedIndices[m]].subject) == 0) {
                    if (!printedHeader) {
                        printf("\n================== RELATED FORMULAS (SAME SUBJECT) ==================\n");
                        printedHeader = 1;
                    }
                    displayFormula(&formulas[i]);
                    shownRelated++;
                    break;
                }
            }
        }
    }
}

static void searchFormulas(const struct Formula *formulas, int formulaCount) {
    char keyword[100];
    int subjectChoice;
    int unitFilter;
    int matchedIndices[MAX_FORMULAS];
    int matchCount = 0;

    printHeader("SEARCH IMPORTANT FORMULAS");

    subjectChoice = selectSubject(1, "All Subjects");
    unitFilter = readIntInRange("Enter Unit number (0 for All Units, 1-10): ", 0, MAX_UNITS);
    readLine("Enter keyword (topic/formula name, or press Enter for all in filter): ",
             keyword, (int)sizeof(keyword), 1);

    for (int i = 0; i < formulaCount; i++) {
        int subjectMatches = (subjectChoice == 0) ||
                             (strcmp(formulas[i].subject, SUBJECTS[subjectChoice - 1]) == 0);
        int unitMatches = (unitFilter == 0) || (formulas[i].unit == unitFilter);
        int keywordMatches = (keyword[0] == '\0') ||
                             strContainsIgnoreCase(formulas[i].topic, keyword) ||
                             strContainsIgnoreCase(formulas[i].expression, keyword) ||
                             strContainsIgnoreCase(formulas[i].explanation, keyword);

        if (subjectMatches && unitMatches && keywordMatches) {
            matchedIndices[matchCount++] = i;
        }
    }

    printf("\nSearch Results (%d found):\n", matchCount);
    if (matchCount == 0) {
        printSeparator();
        printf("No matching formulas found. Try a broader keyword or choose All Units.\n");
        printSeparator();
    } else {
        for (int i = 0; i < matchCount; i++) {
            displayFormula(&formulas[matchedIndices[i]]);
        }
        if (keyword[0] != '\0') {
            displayRelatedFormulas(formulas, formulaCount, matchedIndices, matchCount);
        }
    }

    pauseScreen();
}

static void browseNotes(const struct Note *notes, int noteCount) {
    int subjectChoice;
    int unitFilter;
    char keyword[100];
    int matchCount = 0;

    printHeader("BROWSE NOTES BY SUBJECT & UNIT");

    subjectChoice = selectSubject(0, "Back to Main Menu");
    if (subjectChoice == 0) {
        return;
    }

    const char *selectedSubject = SUBJECTS[subjectChoice - 1];
    unitFilter = readIntInRange("Enter Unit number (0 for All Units, 1-10): ", 0, MAX_UNITS);
    readLine("Optional keyword filter (press Enter to view all): ",
             keyword, (int)sizeof(keyword), 1);

    printf("\nNotes for %s", selectedSubject);
    if (unitFilter == 0) {
        printf(" (All Units):\n");
    } else {
        printf(" (Unit %d):\n", unitFilter);
    }

    for (int i = 0; i < noteCount; i++) {
        int subjectMatches = (strcmp(notes[i].subject, selectedSubject) == 0);
        int unitMatches = (unitFilter == 0) || (notes[i].unit == unitFilter);
        int keywordMatches = (keyword[0] == '\0') ||
                             strContainsIgnoreCase(notes[i].topic, keyword) ||
                             strContainsIgnoreCase(notes[i].content, keyword) ||
                             strContainsIgnoreCase(notes[i].category, keyword);

        if (subjectMatches && unitMatches && keywordMatches) {
            displayNote(&notes[i]);
            matchCount++;
        }
    }

    if (matchCount == 0) {
        printSeparator();
        printf("No notes found for this selection.\n");
        printSeparator();
    } else {
        printf("\nTotal notes displayed: %d\n", matchCount);
    }

    pauseScreen();
}

static int getNextFormulaId(const struct Formula *formulas, int count) {
    int maxId = 0;
    for (int i = 0; i < count; i++) {
        if (formulas[i].id > maxId) {
            maxId = formulas[i].id;
        }
    }
    return maxId + 1;
}

static int getNextNoteId(const struct Note *notes, int count) {
    int maxId = 0;
    for (int i = 0; i < count; i++) {
        if (notes[i].id > maxId) {
            maxId = notes[i].id;
        }
    }
    return maxId + 1;
}

static void addNewContent(
    struct Formula *formulas,
    int *formulaCount,
    struct Note *notes,
    int *noteCount
) {
    int subjectChoice;
    int unit;
    int categoryChoice;
    char topic[100];

    printHeader("ADD NEW FORMULA OR NOTE");

    subjectChoice = selectSubject(0, "Cancel and Return");
    if (subjectChoice == 0) {
        return;
    }

    const char *selectedSubject = SUBJECTS[subjectChoice - 1];
    unit = readIntInRange("Enter Unit number (1-10): ", 1, MAX_UNITS);

    printf("\nSelect Category:\n");
    printf("  1. Formula\n");
    printf("  2. Definition\n");
    printf("  3. Summary\n");
    categoryChoice = readIntInRange("Enter your choice (1-3): ", 1, 3);

    readLine("Enter Topic / Formula Name: ", topic, (int)sizeof(topic), 0);

    if (categoryChoice == 1) {
        char expression[200];
        char explanation[300];

        if (*formulaCount >= MAX_FORMULAS) {
            printf("Error: Formula storage limit (%d) reached.\n", MAX_FORMULAS);
            pauseScreen();
            return;
        }

        readLine("Enter Mathematical Expression: ", expression, (int)sizeof(expression), 0);
        readLine("Enter Short Explanation: ", explanation, (int)sizeof(explanation), 0);

        int newId = getNextFormulaId(formulas, *formulaCount);
        addFormulaRecord(formulas, formulaCount, newId, selectedSubject, unit,
                         topic, expression, explanation);

        if (saveAllFormulas(formulas, *formulaCount)) {
            printf("\nFormula added and saved permanently to %s (ID: %d).\n",
                   FORMULAS_FILE, newId);
        } else {
            printf("\nWarning: Formula added in memory, but failed to write %s.\n",
                   FORMULAS_FILE);
        }
    } else {
        char content[500];
        const char *categoryLabel = (categoryChoice == 2) ? "Definition" : "Summary";

        if (*noteCount >= MAX_NOTES) {
            printf("Error: Note storage limit (%d) reached.\n", MAX_NOTES);
            pauseScreen();
            return;
        }

        readLine("Enter Note / Definition Content: ", content, (int)sizeof(content), 0);

        int newId = getNextNoteId(notes, *noteCount);
        addNoteRecord(notes, noteCount, newId, selectedSubject, unit,
                      topic, categoryLabel, content);

        if (saveAllNotes(notes, *noteCount)) {
            printf("\n%s added and saved permanently to %s (ID: %d).\n",
                   categoryLabel, NOTES_FILE, newId);
        } else {
            printf("\nWarning: Note added in memory, but failed to write %s.\n",
                   NOTES_FILE);
        }
    }

    pauseScreen();
}

/* ---------- Main Entry Point ---------- */

int main(void) {
    struct Formula formulas[MAX_FORMULAS];
    struct Note notes[MAX_NOTES];
    int formulaCount = 0;
    int noteCount = 0;
    int choice;

    initializeRepository(formulas, &formulaCount, notes, &noteCount);

    while (1) {
        printHeader("SYLLABUSVAULT - SMART EXAM FORMULA & NOTES FINDER");
        printf("  Loaded: %d Formulas | %d Revision Notes\n", formulaCount, noteCount);
        printSeparator();
        printf("  1. View All Subjects\n");
        printf("  2. Search Important Formulas\n");
        printf("  3. Browse Notes by Subject and Unit\n");
        printf("  4. Add New Formula or Note\n");
        printf("  5. Exit\n");
        printSeparator();

        choice = readIntInRange("Enter your choice (1-5): ", 1, 5);

        switch (choice) {
            case 1:
                viewAllSubjects(formulas, formulaCount, notes, noteCount);
                break;
            case 2:
                searchFormulas(formulas, formulaCount);
                break;
            case 3:
                browseNotes(notes, noteCount);
                break;
            case 4:
                addNewContent(formulas, &formulaCount, notes, &noteCount);
                break;
            case 5:
                printf("\nThank you for using SyllabusVault. Best of luck with your exams!\n");
                return 0;
            default:
                printf("Invalid choice.\n");
                break;
        }
    }

    return 0;
}
