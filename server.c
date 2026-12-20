#ifdef _WIN32
#define _WIN32_WINNT 0x0601
#include <winsock2.h>
#include <ws2tcpip.h>
typedef int socklen_t;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define closesocket close
#endif

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PORT 8090
#define MAX_FORMULAS 200
#define MAX_NOTES 200
#define NUM_SUBJECTS 4
#define LINE_BUFFER_SIZE 1024
#define REQ_BUFFER_SIZE 16384
#define RESP_BUFFER_SIZE 65536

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

static struct Formula g_formulas[MAX_FORMULAS];
static int g_formulaCount = 0;

static struct Note g_notes[MAX_NOTES];
static int g_noteCount = 0;

/* ---------- String & Encoding Helpers ---------- */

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

static int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static void urlDecode(const char *src, char *dest, int destSize) {
    int i = 0;
    while (*src != '\0' && i < destSize - 1) {
        if (*src == '+') {
            dest[i++] = ' ';
            src++;
        } else if (*src == '%' && src[1] != '\0' && src[2] != '\0') {
            int hi = hexVal(src[1]);
            int lo = hexVal(src[2]);
            if (hi >= 0 && lo >= 0) {
                dest[i++] = (char)((hi << 4) | lo);
                src += 3;
            } else {
                dest[i++] = *src++;
            }
        } else {
            dest[i++] = *src++;
        }
    }
    dest[i] = '\0';
}

static void getQueryParam(const char *query, const char *key, char *out, int outSize) {
    size_t keyLen = strlen(key);
    const char *p = query;
    out[0] = '\0';

    while (*p != '\0') {
        const char *amp = strchr(p, '&');
        size_t partLen = amp ? (size_t)(amp - p) : strlen(p);

        if (partLen > keyLen && strncmp(p, key, keyLen) == 0 && p[keyLen] == '=') {
            char encoded[1024];
            size_t valLen = partLen - keyLen - 1;
            if (valLen >= sizeof(encoded)) {
                valLen = sizeof(encoded) - 1;
            }
            memcpy(encoded, p + keyLen + 1, valLen);
            encoded[valLen] = '\0';
            urlDecode(encoded, out, outSize);
            sanitizeText(out);
            trimWhitespace(out);
            return;
        }

        if (!amp) break;
        p = amp + 1;
    }
}

static void bufAppend(char *buf, size_t bufSize, size_t *len, const char *str) {
    size_t sLen = strlen(str);
    if (*len + sLen >= bufSize - 1) {
        if (*len < bufSize - 1) {
            size_t copy = bufSize - 1 - *len;
            memcpy(buf + *len, str, copy);
            *len += copy;
            buf[*len] = '\0';
        }
        return;
    }
    memcpy(buf + *len, str, sLen);
    *len += sLen;
    buf[*len] = '\0';
}

static void bufAppendJsonString(char *buf, size_t bufSize, size_t *len, const char *str) {
    bufAppend(buf, bufSize, len, "\"");
    for (const char *p = str; *p != '\0'; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '"') {
            bufAppend(buf, bufSize, len, "\\\"");
        } else if (c == '\\') {
            bufAppend(buf, bufSize, len, "\\\\");
        } else if (c == '\b') {
            bufAppend(buf, bufSize, len, "\\b");
        } else if (c == '\f') {
            bufAppend(buf, bufSize, len, "\\f");
        } else if (c == '\n') {
            bufAppend(buf, bufSize, len, "\\n");
        } else if (c == '\r') {
            bufAppend(buf, bufSize, len, "\\r");
        } else if (c == '\t') {
            bufAppend(buf, bufSize, len, "\\t");
        } else if (c < 0x20) {
            bufAppend(buf, bufSize, len, " ");
        } else {
            char tmp[2] = { (char)c, '\0' };
            bufAppend(buf, bufSize, len, tmp);
        }
    }
    bufAppend(buf, bufSize, len, "\"");
}

/* ---------- Data Layer (shares formulas.txt & notes.txt) ---------- */

static int splitTabFields(char *line, char *fields[], int maxFields) {
    int count = 0;
    char *ptr = line;
    if (line[0] == '\0') return 0;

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
    int id,
    const char *subject,
    int unit,
    const char *topic,
    const char *expression,
    const char *explanation
) {
    if (g_formulaCount >= MAX_FORMULAS) return;
    struct Formula *f = &g_formulas[g_formulaCount];
    f->id = id;
    snprintf(f->subject, sizeof(f->subject), "%s", subject);
    f->unit = unit;
    snprintf(f->topic, sizeof(f->topic), "%s", topic);
    snprintf(f->expression, sizeof(f->expression), "%s", expression);
    snprintf(f->explanation, sizeof(f->explanation), "%s", explanation);
    g_formulaCount++;
}

static void addNoteRecord(
    int id,
    const char *subject,
    int unit,
    const char *topic,
    const char *category,
    const char *content
) {
    if (g_noteCount >= MAX_NOTES) return;
    struct Note *n = &g_notes[g_noteCount];
    n->id = id;
    snprintf(n->subject, sizeof(n->subject), "%s", subject);
    n->unit = unit;
    snprintf(n->topic, sizeof(n->topic), "%s", topic);
    snprintf(n->category, sizeof(n->category), "%s", category);
    snprintf(n->content, sizeof(n->content), "%s", content);
    g_noteCount++;
}

static int saveAllFormulas(void) {
    FILE *fp = fopen(FORMULAS_FILE, "w");
    if (!fp) return 0;
    for (int i = 0; i < g_formulaCount; i++) {
        fprintf(fp, "%d\t%s\t%d\t%s\t%s\t%s\n",
                g_formulas[i].id,
                g_formulas[i].subject,
                g_formulas[i].unit,
                g_formulas[i].topic,
                g_formulas[i].expression,
                g_formulas[i].explanation);
    }
    fclose(fp);
    return 1;
}

static int saveAllNotes(void) {
    FILE *fp = fopen(NOTES_FILE, "w");
    if (!fp) return 0;
    for (int i = 0; i < g_noteCount; i++) {
        fprintf(fp, "%d\t%s\t%d\t%s\t%s\t%s\n",
                g_notes[i].id,
                g_notes[i].subject,
                g_notes[i].unit,
                g_notes[i].topic,
                g_notes[i].category,
                g_notes[i].content);
    }
    fclose(fp);
    return 1;
}

static void loadSampleFormulas(void) {
    g_formulaCount = 0;
    addFormulaRecord(1, SUBJECTS[0], 1, "Ohm's Law", "V = I * R",
        "Voltage across a conductor is directly proportional to current and resistance at constant temperature.");
    addFormulaRecord(2, SUBJECTS[0], 1, "Electrical Power Formula", "P = V * I = I^2 * R = V^2 / R",
        "Electric power is the rate of electrical energy transfer in a circuit (measured in Watts).");
    addFormulaRecord(3, SUBJECTS[0], 2, "Kirchhoff's Current Law (KCL) & Voltage Law (KVL)",
        "Sum(I_in) = Sum(I_out)  |  Sum(V_loop) = 0",
        "KCL: algebraic sum of currents at a node is zero. KVL: algebraic sum of voltages in a closed loop is zero.");
    addFormulaRecord(4, SUBJECTS[0], 2, "Electrical Energy", "E = P * t = V * I * t",
        "Total electrical energy consumed over time t (in Joules or kWh).");

    addFormulaRecord(5, SUBJECTS[1], 1, "Arithmetic Operators",
        "+ (Add), - (Sub), * (Mul), / (Div), % (Modulus)",
        "Standard binary operators for numeric calculations; % returns integer division remainder.");
    addFormulaRecord(6, SUBJECTS[1], 2, "Loop Syntax (for, while, do-while)",
        "for(init; cond; upd) { }  |  while(cond) { }  |  do { } while(cond);",
        "Control structures to repeat a block of code while a condition remains true.");
    addFormulaRecord(7, SUBJECTS[1], 3, "Array Declaration & Indexing",
        "type arr[N];  /* valid indices: 0 to N-1 */",
        "Stores N elements of the same data type in contiguous memory locations.");
    addFormulaRecord(8, SUBJECTS[1], 4, "Pointer Basics",
        "int *p = &x;  /* & gets address, * dereferences value */",
        "A pointer variable stores the memory address of another variable.");

    addFormulaRecord(9, SUBJECTS[2], 1, "Newton's Second Law of Motion", "F = m * a",
        "Net force acting on an object equals its mass multiplied by its acceleration.");
    addFormulaRecord(10, SUBJECTS[2], 1, "Equations of Motion (Constant Acceleration)",
        "v = u + a*t  |  s = u*t + 0.5*a*t^2  |  v^2 = u^2 + 2*a*s",
        "Relates initial velocity (u), final velocity (v), acceleration (a), time (t), and displacement (s).");
    addFormulaRecord(11, SUBJECTS[2], 2, "Work-Energy Theorem",
        "W_net = Delta KE = 0.5 * m * v^2 - 0.5 * m * u^2",
        "Net work done by all forces acting on a body equals the change in its kinetic energy.");
    addFormulaRecord(12, SUBJECTS[2], 3, "Wave Equation",
        "v = f * lambda  |  y(x,t) = A * sin(k*x - w*t)",
        "Wave speed equals frequency times wavelength; sinusoidal form describes displacement in space and time.");

    addFormulaRecord(13, SUBJECTS[3], 1, "Power Rule of Differentiation",
        "d/dx(x^n) = n * x^(n-1)",
        "Multiply the power by the coefficient and reduce the exponent by one.");
    addFormulaRecord(14, SUBJECTS[3], 1, "Product Rule of Differentiation",
        "d/dx(u * v) = u * (dv/dx) + v * (du/dx)",
        "Derivative of a product equals first function times derivative of second plus second times derivative of first.");
    addFormulaRecord(15, SUBJECTS[3], 2, "Basic Integration Formulas",
        "Integral(x^n dx) = x^(n+1)/(n+1) + C  (n != -1)  |  Integral(1/x dx) = ln|x| + C",
        "Antiderivative rules for power functions and reciprocals with integration constant C.");
    addFormulaRecord(16, SUBJECTS[3], 3, "Standard Limits",
        "lim(x->0) sin(x)/x = 1  |  lim(x->0) (1 + x)^(1/x) = e",
        "Fundamental trigonometric and exponential limits used in calculus derivations.");
    addFormulaRecord(17, SUBJECTS[3], 4, "Matrix Determinant (2x2) & Inverse",
        "det(A) = a*d - b*c  |  A^(-1) = (1/det(A)) * [d, -b; -c, a]",
        "A 2x2 matrix is invertible if and only if its determinant is non-zero.");
}

static void loadSampleNotes(void) {
    g_noteCount = 0;
    addNoteRecord(1, SUBJECTS[0], 1, "Ohmic vs Non-Ohmic Conductors", "Definition",
        "Ohmic conductors obey Ohm's law with a linear V-I graph (e.g., copper). Non-ohmic devices have nonlinear V-I curves (e.g., diodes).");
    addNoteRecord(2, SUBJECTS[0], 2, "Kirchhoff's Laws Quick Summary", "Summary",
        "KCL is based on conservation of charge at a junction. KVL is based on conservation of energy around any closed circuit loop.");

    addNoteRecord(3, SUBJECTS[1], 1, "Operator Precedence Note", "Summary",
        "Arithmetic precedence order: *, /, % are evaluated before + and -. Use parentheses to make complex expressions clear.");
    addNoteRecord(4, SUBJECTS[1], 3, "Array Concepts", "Definition",
        "An array name acts as a constant pointer to its first element (&arr[0]). Always check bounds (0 to N-1) to avoid undefined behavior.");
    addNoteRecord(5, SUBJECTS[1], 4, "Pointer Basics & Null Pointers", "Summary",
        "Always initialize pointers before dereferencing. Set unused pointers to NULL to prevent dangling pointer bugs.");

    addNoteRecord(6, SUBJECTS[2], 1, "Newton's Three Laws", "Summary",
        "1st Law: Inertia. 2nd Law: F = m*a. 3rd Law: Every action has an equal and opposite reaction on different bodies.");
    addNoteRecord(7, SUBJECTS[2], 2, "Conservative Forces & Energy", "Definition",
        "A force is conservative if work done is path-independent (e.g., gravity). Total mechanical energy (KE + PE) stays constant.");
    addNoteRecord(8, SUBJECTS[2], 3, "Transverse vs Longitudinal Waves", "Definition",
        "In transverse waves particles vibrate perpendicular to propagation (light). In longitudinal waves they vibrate parallel (sound).");

    addNoteRecord(9, SUBJECTS[3], 1, "Differentiation & Continuity", "Summary",
        "Every differentiable function is continuous, but a continuous function is not necessarily differentiable (e.g., |x| at x = 0).");
    addNoteRecord(10, SUBJECTS[3], 2, "Definite vs Indefinite Integral", "Definition",
        "Indefinite integrals represent a family of functions (+ C). Definite integrals compute signed area between limits [a, b].");
    addNoteRecord(11, SUBJECTS[3], 4, "Matrices & Rank Summary", "Summary",
        "The rank of a matrix is the maximum number of linearly independent rows or columns. Singular matrices have determinant 0.");
}

static void initializeRepository(void) {
    char line[LINE_BUFFER_SIZE];
    FILE *fp = fopen(FORMULAS_FILE, "r");
    if (fp) {
        g_formulaCount = 0;
        while (fgets(line, (int)sizeof(line), fp) && g_formulaCount < MAX_FORMULAS) {
            char *fields[6];
            size_t len = strlen(line);
            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
                line[--len] = '\0';
            }
            if (splitTabFields(line, fields, 6) == 6) {
                int id = atoi(fields[0]);
                int unit = atoi(fields[2]);
                if (id > 0 && unit > 0) {
                    addFormulaRecord(id, fields[1], unit, fields[3], fields[4], fields[5]);
                }
            }
        }
        fclose(fp);
    }
    if (g_formulaCount == 0) {
        loadSampleFormulas();
        saveAllFormulas();
    }

    fp = fopen(NOTES_FILE, "r");
    if (fp) {
        g_noteCount = 0;
        while (fgets(line, (int)sizeof(line), fp) && g_noteCount < MAX_NOTES) {
            char *fields[6];
            size_t len = strlen(line);
            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
                line[--len] = '\0';
            }
            if (splitTabFields(line, fields, 6) == 6) {
                int id = atoi(fields[0]);
                int unit = atoi(fields[2]);
                if (id > 0 && unit > 0) {
                    addNoteRecord(id, fields[1], unit, fields[3], fields[4], fields[5]);
                }
            }
        }
        fclose(fp);
    }
    if (g_noteCount == 0) {
        loadSampleNotes();
        saveAllNotes();
    }
}

static int nextFormulaId(void) {
    int maxId = 0;
    for (int i = 0; i < g_formulaCount; i++) {
        if (g_formulas[i].id > maxId) maxId = g_formulas[i].id;
    }
    return maxId + 1;
}

static int nextNoteId(void) {
    int maxId = 0;
    for (int i = 0; i < g_noteCount; i++) {
        if (g_notes[i].id > maxId) maxId = g_notes[i].id;
    }
    return maxId + 1;
}

/* ---------- HTTP Response Helpers ---------- */

static void sendAll(SOCKET sock, const char *data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int n = send(sock, data + sent, (int)(len - sent), 0);
        if (n <= 0) break;
        sent += (size_t)n;
    }
}

static void sendHttpResponse(
    SOCKET sock,
    const char *status,
    const char *contentType,
    const char *body,
    size_t bodyLen
) {
    char header[512];
    int headerLen = snprintf(header, sizeof(header),
        "HTTP/1.1 %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %lu\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Cache-Control: no-store\r\n"
        "Connection: close\r\n\r\n",
        status, contentType, (unsigned long)bodyLen);

    sendAll(sock, header, (size_t)headerLen);
    if (bodyLen > 0) {
        sendAll(sock, body, bodyLen);
    }
}

static void sendJson(SOCKET sock, const char *status, const char *json) {
    sendHttpResponse(sock, status, "application/json; charset=utf-8", json, strlen(json));
}

static void sendStaticFile(SOCKET sock, const char *path, const char *contentType) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        sendJson(sock, "404 Not Found", "{\"error\":\"File not found\"}");
        return;
    }

    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (size < 0 || size > 1024 * 1024) {
        fclose(fp);
        sendJson(sock, "500 Internal Server Error", "{\"error\":\"Invalid file size\"}");
        return;
    }

    char *data = (char *)malloc((size_t)size + 1);
    if (!data) {
        fclose(fp);
        sendJson(sock, "500 Internal Server Error", "{\"error\":\"Out of memory\"}");
        return;
    }

    size_t readLen = fread(data, 1, (size_t)size, fp);
    fclose(fp);
    data[readLen] = '\0';

    sendHttpResponse(sock, "200 OK", contentType, data, readLen);
    free(data);
}

static void appendFormulaJson(char *buf, size_t bufSize, size_t *len, const struct Formula *f) {
    char num[32];
    bufAppend(buf, bufSize, len, "{\"id\":");
    snprintf(num, sizeof(num), "%d", f->id);
    bufAppend(buf, bufSize, len, num);
    bufAppend(buf, bufSize, len, ",\"subject\":");
    bufAppendJsonString(buf, bufSize, len, f->subject);
    bufAppend(buf, bufSize, len, ",\"unit\":");
    snprintf(num, sizeof(num), "%d", f->unit);
    bufAppend(buf, bufSize, len, num);
    bufAppend(buf, bufSize, len, ",\"topic\":");
    bufAppendJsonString(buf, bufSize, len, f->topic);
    bufAppend(buf, bufSize, len, ",\"expression\":");
    bufAppendJsonString(buf, bufSize, len, f->expression);
    bufAppend(buf, bufSize, len, ",\"explanation\":");
    bufAppendJsonString(buf, bufSize, len, f->explanation);
    bufAppend(buf, bufSize, len, "}");
}

static void appendNoteJson(char *buf, size_t bufSize, size_t *len, const struct Note *n) {
    char num[32];
    bufAppend(buf, bufSize, len, "{\"id\":");
    snprintf(num, sizeof(num), "%d", n->id);
    bufAppend(buf, bufSize, len, num);
    bufAppend(buf, bufSize, len, ",\"subject\":");
    bufAppendJsonString(buf, bufSize, len, n->subject);
    bufAppend(buf, bufSize, len, ",\"unit\":");
    snprintf(num, sizeof(num), "%d", n->unit);
    bufAppend(buf, bufSize, len, num);
    bufAppend(buf, bufSize, len, ",\"topic\":");
    bufAppendJsonString(buf, bufSize, len, n->topic);
    bufAppend(buf, bufSize, len, ",\"category\":");
    bufAppendJsonString(buf, bufSize, len, n->category);
    bufAppend(buf, bufSize, len, ",\"content\":");
    bufAppendJsonString(buf, bufSize, len, n->content);
    bufAppend(buf, bufSize, len, "}");
}

/* ---------- API Handlers ---------- */

static void handleGetSubjects(SOCKET sock) {
    char out[4096];
    size_t len = 0;
    char num[32];

    out[0] = '\0';
    bufAppend(out, sizeof(out), &len, "{\"totalFormulas\":");
    snprintf(num, sizeof(num), "%d", g_formulaCount);
    bufAppend(out, sizeof(out), &len, num);
    bufAppend(out, sizeof(out), &len, ",\"totalNotes\":");
    snprintf(num, sizeof(num), "%d", g_noteCount);
    bufAppend(out, sizeof(out), &len, num);
    bufAppend(out, sizeof(out), &len, ",\"subjects\":[");

    for (int i = 0; i < NUM_SUBJECTS; i++) {
        int fc = 0, nc = 0;
        for (int j = 0; j < g_formulaCount; j++) {
            if (strcmp(g_formulas[j].subject, SUBJECTS[i]) == 0) fc++;
        }
        for (int j = 0; j < g_noteCount; j++) {
            if (strcmp(g_notes[j].subject, SUBJECTS[i]) == 0) nc++;
        }
        if (i > 0) bufAppend(out, sizeof(out), &len, ",");
        bufAppend(out, sizeof(out), &len, "{\"name\":");
        bufAppendJsonString(out, sizeof(out), &len, SUBJECTS[i]);
        bufAppend(out, sizeof(out), &len, ",\"formulas\":");
        snprintf(num, sizeof(num), "%d", fc);
        bufAppend(out, sizeof(out), &len, num);
        bufAppend(out, sizeof(out), &len, ",\"notes\":");
        snprintf(num, sizeof(num), "%d", nc);
        bufAppend(out, sizeof(out), &len, num);
        bufAppend(out, sizeof(out), &len, "}");
    }
    bufAppend(out, sizeof(out), &len, "]}");
    sendJson(sock, "200 OK", out);
}

static void handleGetFormulas(SOCKET sock, const char *query) {
    char subject[64], unitStr[16], keyword[128];
    int unitFilter = 0;
    int matched[MAX_FORMULAS];
    int matchCount = 0;
    char out[RESP_BUFFER_SIZE];
    size_t len = 0;

    getQueryParam(query, "subject", subject, (int)sizeof(subject));
    getQueryParam(query, "unit", unitStr, (int)sizeof(unitStr));
    getQueryParam(query, "q", keyword, (int)sizeof(keyword));
    if (unitStr[0] != '\0') unitFilter = atoi(unitStr);

    for (int i = 0; i < g_formulaCount; i++) {
        int subOk = (subject[0] == '\0' || strcmp(subject, "All") == 0 ||
                     strcmp(g_formulas[i].subject, subject) == 0);
        int unitOk = (unitFilter <= 0 || g_formulas[i].unit == unitFilter);
        int keyOk = (keyword[0] == '\0') ||
                    strContainsIgnoreCase(g_formulas[i].topic, keyword) ||
                    strContainsIgnoreCase(g_formulas[i].expression, keyword) ||
                    strContainsIgnoreCase(g_formulas[i].explanation, keyword) ||
                    strContainsIgnoreCase(g_formulas[i].subject, keyword);
        if (subOk && unitOk && keyOk) {
            matched[matchCount++] = i;
        }
    }

    out[0] = '\0';
    bufAppend(out, sizeof(out), &len, "{\"formulas\":[");
    for (int i = 0; i < matchCount; i++) {
        if (i > 0) bufAppend(out, sizeof(out), &len, ",");
        appendFormulaJson(out, sizeof(out), &len, &g_formulas[matched[i]]);
    }
    bufAppend(out, sizeof(out), &len, "],\"related\":[");

    if (keyword[0] != '\0' && matchCount > 0) {
        int relatedCount = 0;
        /* First pass: same subject and unit */
        for (int i = 0; i < g_formulaCount && relatedCount < 3; i++) {
            int already = 0;
            for (int m = 0; m < matchCount; m++) {
                if (matched[m] == i) { already = 1; break; }
            }
            if (already) continue;

            for (int m = 0; m < matchCount; m++) {
                if (strcmp(g_formulas[i].subject, g_formulas[matched[m]].subject) == 0 &&
                    g_formulas[i].unit == g_formulas[matched[m]].unit) {
                    if (relatedCount > 0) bufAppend(out, sizeof(out), &len, ",");
                    appendFormulaJson(out, sizeof(out), &len, &g_formulas[i]);
                    relatedCount++;
                    break;
                }
            }
        }
        /* Second pass: same subject if none in same unit */
        if (relatedCount == 0) {
            for (int i = 0; i < g_formulaCount && relatedCount < 3; i++) {
                int already = 0;
                for (int m = 0; m < matchCount; m++) {
                    if (matched[m] == i) { already = 1; break; }
                }
                if (already) continue;

                for (int m = 0; m < matchCount; m++) {
                    if (strcmp(g_formulas[i].subject, g_formulas[matched[m]].subject) == 0) {
                        if (relatedCount > 0) bufAppend(out, sizeof(out), &len, ",");
                        appendFormulaJson(out, sizeof(out), &len, &g_formulas[i]);
                        relatedCount++;
                        break;
                    }
                }
            }
        }
    }

    bufAppend(out, sizeof(out), &len, "]}");
    sendJson(sock, "200 OK", out);
}

static void handleGetNotes(SOCKET sock, const char *query) {
    char subject[64], unitStr[16], keyword[128];
    int unitFilter = 0;
    int count = 0;
    char out[RESP_BUFFER_SIZE];
    size_t len = 0;

    getQueryParam(query, "subject", subject, (int)sizeof(subject));
    getQueryParam(query, "unit", unitStr, (int)sizeof(unitStr));
    getQueryParam(query, "q", keyword, (int)sizeof(keyword));
    if (unitStr[0] != '\0') unitFilter = atoi(unitStr);

    out[0] = '\0';
    bufAppend(out, sizeof(out), &len, "{\"notes\":[");
    for (int i = 0; i < g_noteCount; i++) {
        int subOk = (subject[0] == '\0' || strcmp(subject, "All") == 0 ||
                     strcmp(g_notes[i].subject, subject) == 0);
        int unitOk = (unitFilter <= 0 || g_notes[i].unit == unitFilter);
        int keyOk = (keyword[0] == '\0') ||
                    strContainsIgnoreCase(g_notes[i].topic, keyword) ||
                    strContainsIgnoreCase(g_notes[i].content, keyword) ||
                    strContainsIgnoreCase(g_notes[i].category, keyword) ||
                    strContainsIgnoreCase(g_notes[i].subject, keyword);
        if (subOk && unitOk && keyOk) {
            if (count > 0) bufAppend(out, sizeof(out), &len, ",");
            appendNoteJson(out, sizeof(out), &len, &g_notes[i]);
            count++;
        }
    }
    bufAppend(out, sizeof(out), &len, "]}");
    sendJson(sock, "200 OK", out);
}

static int isValidSubject(const char *subject) {
    for (int i = 0; i < NUM_SUBJECTS; i++) {
        if (strcmp(subject, SUBJECTS[i]) == 0) return 1;
    }
    return 0;
}

static void handlePostFormula(SOCKET sock, const char *body) {
    char subject[50], unitStr[16], topic[100], expression[200], explanation[300];
    getQueryParam(body, "subject", subject, (int)sizeof(subject));
    getQueryParam(body, "unit", unitStr, (int)sizeof(unitStr));
    getQueryParam(body, "topic", topic, (int)sizeof(topic));
    getQueryParam(body, "expression", expression, (int)sizeof(expression));
    getQueryParam(body, "explanation", explanation, (int)sizeof(explanation));

    int unit = atoi(unitStr);
    if (!isValidSubject(subject) || unit < 1 || unit > 10 ||
        topic[0] == '\0' || expression[0] == '\0' || explanation[0] == '\0') {
        sendJson(sock, "400 Bad Request",
                 "{\"error\":\"Please fill in all fields with valid values.\"}");
        return;
    }
    if (g_formulaCount >= MAX_FORMULAS) {
        sendJson(sock, "507 Insufficient Storage",
                 "{\"error\":\"Formula storage limit reached.\"}");
        return;
    }

    int id = nextFormulaId();
    addFormulaRecord(id, subject, unit, topic, expression, explanation);
    if (!saveAllFormulas()) {
        sendJson(sock, "500 Internal Server Error",
                 "{\"error\":\"Failed to write formulas.txt.\"}");
        return;
    }

    char out[2048];
    size_t len = 0;
    out[0] = '\0';
    bufAppend(out, sizeof(out), &len, "{\"ok\":true,\"formula\":");
    appendFormulaJson(out, sizeof(out), &len, &g_formulas[g_formulaCount - 1]);
    bufAppend(out, sizeof(out), &len, "}");
    sendJson(sock, "201 Created", out);
}

static void handlePostNote(SOCKET sock, const char *body) {
    char subject[50], unitStr[16], topic[100], category[30], content[500];
    getQueryParam(body, "subject", subject, (int)sizeof(subject));
    getQueryParam(body, "unit", unitStr, (int)sizeof(unitStr));
    getQueryParam(body, "topic", topic, (int)sizeof(topic));
    getQueryParam(body, "category", category, (int)sizeof(category));
    getQueryParam(body, "content", content, (int)sizeof(content));

    int unit = atoi(unitStr);
    if (strcmp(category, "Definition") != 0 && strcmp(category, "Summary") != 0) {
        snprintf(category, sizeof(category), "%s", "Summary");
    }
    if (!isValidSubject(subject) || unit < 1 || unit > 10 ||
        topic[0] == '\0' || content[0] == '\0') {
        sendJson(sock, "400 Bad Request",
                 "{\"error\":\"Please fill in all fields with valid values.\"}");
        return;
    }
    if (g_noteCount >= MAX_NOTES) {
        sendJson(sock, "507 Insufficient Storage",
                 "{\"error\":\"Note storage limit reached.\"}");
        return;
    }

    int id = nextNoteId();
    addNoteRecord(id, subject, unit, topic, category, content);
    if (!saveAllNotes()) {
        sendJson(sock, "500 Internal Server Error",
                 "{\"error\":\"Failed to write notes.txt.\"}");
        return;
    }

    char out[2048];
    size_t len = 0;
    out[0] = '\0';
    bufAppend(out, sizeof(out), &len, "{\"ok\":true,\"note\":");
    appendNoteJson(out, sizeof(out), &len, &g_notes[g_noteCount - 1]);
    bufAppend(out, sizeof(out), &len, "}");
    sendJson(sock, "201 Created", out);
}

/* ---------- Request Parser & Router ---------- */

static int getContentLength(const char *headers) {
    const char *p = headers;
    while (*p != '\0') {
        if (strContainsIgnoreCase(p, "content-length:") &&
            tolower((unsigned char)p[0]) == 'c') {
            const char *colon = strchr(p, ':');
            if (colon) return atoi(colon + 1);
        }
        p = strchr(p, '\n');
        if (!p) break;
        p++;
    }
    return 0;
}

static void handleClient(SOCKET client) {
    char buffer[REQ_BUFFER_SIZE];
    int total = 0;
    char *headerEnd = NULL;

    while (total < REQ_BUFFER_SIZE - 1) {
        int n = recv(client, buffer + total, REQ_BUFFER_SIZE - 1 - total, 0);
        if (n <= 0) break;
        total += n;
        buffer[total] = '\0';
        headerEnd = strstr(buffer, "\r\n\r\n");
        if (headerEnd) break;
    }

    if (!headerEnd) {
        closesocket(client);
        return;
    }

    int headerBytes = (int)(headerEnd - buffer) + 4;
    int contentLen = getContentLength(buffer);
    if (contentLen > REQ_BUFFER_SIZE - headerBytes - 1) {
        contentLen = REQ_BUFFER_SIZE - headerBytes - 1;
    }

    while (total - headerBytes < contentLen && total < REQ_BUFFER_SIZE - 1) {
        int n = recv(client, buffer + total, REQ_BUFFER_SIZE - 1 - total, 0);
        if (n <= 0) break;
        total += n;
        buffer[total] = '\0';
    }

    char method[16] = {0};
    char fullPath[1024] = {0};
    if (sscanf(buffer, "%15s %1023s", method, fullPath) != 2) {
        closesocket(client);
        return;
    }

    char path[512];
    const char *query = "";
    char *qmark = strchr(fullPath, '?');
    if (qmark) {
        size_t pLen = (size_t)(qmark - fullPath);
        if (pLen >= sizeof(path)) pLen = sizeof(path) - 1;
        memcpy(path, fullPath, pLen);
        path[pLen] = '\0';
        query = qmark + 1;
    } else {
        size_t pLen = strlen(fullPath);
        if (pLen >= sizeof(path)) pLen = sizeof(path) - 1;
        memcpy(path, fullPath, pLen);
        path[pLen] = '\0';
    }

    const char *body = buffer + headerBytes;

    if (strcmp(method, "GET") == 0) {
        if (strcmp(path, "/") == 0 || strcmp(path, "/index.html") == 0) {
            sendStaticFile(client, "web/index.html", "text/html; charset=utf-8");
        } else if (strcmp(path, "/styles.css") == 0) {
            sendStaticFile(client, "web/styles.css", "text/css; charset=utf-8");
        } else if (strcmp(path, "/app.js") == 0) {
            sendStaticFile(client, "web/app.js", "application/javascript; charset=utf-8");
        } else if (strcmp(path, "/favicon.ico") == 0) {
            sendHttpResponse(client, "204 No Content", "text/plain", "", 0);
        } else if (strcmp(path, "/api/subjects") == 0) {
            handleGetSubjects(client);
        } else if (strcmp(path, "/api/formulas") == 0) {
            handleGetFormulas(client, query);
        } else if (strcmp(path, "/api/notes") == 0) {
            handleGetNotes(client, query);
        } else {
            sendJson(client, "404 Not Found", "{\"error\":\"Endpoint not found\"}");
        }
    } else if (strcmp(method, "POST") == 0) {
        if (strcmp(path, "/api/formulas") == 0) {
            handlePostFormula(client, body);
        } else if (strcmp(path, "/api/notes") == 0) {
            handlePostNote(client, body);
        } else {
            sendJson(client, "404 Not Found", "{\"error\":\"Endpoint not found\"}");
        }
    } else {
        sendJson(client, "405 Method Not Allowed", "{\"error\":\"Method not allowed\"}");
    }

    closesocket(client);
}

int main(void) {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        printf("Failed to initialize Winsock.\n");
        return 1;
    }
#endif

    initializeRepository();

    SOCKET server = socket(AF_INET, SOCK_STREAM, 0);
    if (server == INVALID_SOCKET) {
        printf("Failed to create socket.\n");
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    int opt = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(PORT);

    if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
        printf("Failed to bind to port %d. Is another instance already running?\n", PORT);
        closesocket(server);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    if (listen(server, 16) == SOCKET_ERROR) {
        printf("Failed to listen on port %d.\n", PORT);
        closesocket(server);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    printf("======================================================================\n");
    printf("  ExamHelper Web Server\n");
    printf("======================================================================\n");
    printf("  Loaded  : %d Formulas | %d Revision Notes\n", g_formulaCount, g_noteCount);
    printf("  URL     : http://localhost:%d\n", PORT);
    printf("  Storage : %s & %s\n", FORMULAS_FILE, NOTES_FILE);
    printf("----------------------------------------------------------------------\n");
    printf("  Open http://localhost:%d in your browser. Press Ctrl+C to stop.\n\n", PORT);
    fflush(stdout);

    while (1) {
        struct sockaddr_in clientAddr;
        socklen_t clientLen = sizeof(clientAddr);
        SOCKET client = accept(server, (struct sockaddr *)&clientAddr, &clientLen);
        if (client == INVALID_SOCKET) {
            continue;
        }
        handleClient(client);
    }

    closesocket(server);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
