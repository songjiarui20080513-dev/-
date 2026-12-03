/* Interactive scientific calculator, C11 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <math.h>

#define MAX_SRC 512
#define MAX_STACK 256
#define DERIV_H 1e-5

static char errbuf[160];

static void seterr(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(errbuf, sizeof errbuf, fmt, ap);
    va_end(ap);
}

/* ---------- token and dynamic vector ---------- */

typedef enum { TOK_NUM, TOK_VAR, TOK_OP, TOK_FUNC, TOK_LP, TOK_RP } TokenType;

typedef struct {
    TokenType type;
    double num;
    char op[8];
    int prec;
} Token;

typedef struct {
    Token *a;
    int n, cap;
} Vec;

static int vec_push(Vec *v, Token t) {
    if (v->n == v->cap) {
        int cap = v->cap ? v->cap * 2 : 16;
        Token *p = realloc(v->a, (size_t)cap * sizeof *p);
        if (!p) { seterr("out of memory"); return -1; }
        v->a = p;
        v->cap = cap;
    }
    v->a[v->n++] = t;
    return 0;
}

static void vec_free(Vec *v) {
    free(v->a);
    v->a = NULL;
    v->n = v->cap = 0;
}

static int is_op(const Token *t, const char *s) {
    return t->type == TOK_OP && strcmp(t->op, s) == 0;
}

static int is_unary(const Token *t) { return is_op(t, "u-"); }

static int is_func(const Token *t, const char *s) {
    return t->type == TOK_FUNC && strcmp(t->op, s) == 0;
}

/* + - = 1, * / = 2, unary before '(' or start = 3, ^ = 4,
   unary after any operator = 5 */
static int op_prec(const Token *t) {
    if (is_unary(t)) return t->prec;
    if (is_op(t, "^")) return 4;
    if (is_op(t, "*") || is_op(t, "/")) return 2;
    return 1;
}

static int is_left_assoc(const Token *t) {
    return !is_op(t, "^") && !is_unary(t);
}

/* ---------- lexer ---------- */

static int lex(const char *s, Vec *out, int *has_var) {
    const char *p = s;
    Token prev;
    int prev_exists = 0;
    memset(&prev, 0, sizeof prev);
    *has_var = 0;

    while (*p) {
        Token t;
        memset(&t, 0, sizeof t);

        if (isspace((unsigned char)*p)) { p++; continue; }

        if (isdigit((unsigned char)*p) || *p == '.') {
            char *end;
            t.num = strtod(p, &end);
            if (end == p) { seterr("bad number near %.20s", p); return -1; }
            t.type = TOK_NUM;
            p = end;
        } else if (isalpha((unsigned char)*p)) {
            char name[32];
            int k = 0;
            while (isalpha((unsigned char)*p) && k < 31)
                name[k++] = (char)tolower((unsigned char)*p++);
            name[k] = '\0';
            if (k == 1 && name[0] == 'x') {
                t.type = TOK_VAR;
                *has_var = 1;
            } else if (strcmp(name, "sin") == 0 ||
                       strcmp(name, "cos") == 0 ||
                       strcmp(name, "tan") == 0) {
                t.type = TOK_FUNC;
                strcpy(t.op, name);
            } else {
                seterr("unknown name '%s'", name);
                return -1;
            }
        } else if (*p == '+' || *p == '-') {
            char c = *p++;
            int unary = !prev_exists || prev.type == TOK_LP ||
                        prev.type == TOK_OP || prev.type == TOK_FUNC;
            if (c == '+' && unary) continue;
            t.type = TOK_OP;
            if (c == '-' && unary) {
                strcpy(t.op, "u-");
                t.prec = (!prev_exists || prev.type == TOK_LP) ? 3 : 5;
            } else {
                t.op[0] = c;
                t.op[1] = '\0';
            }
        } else if (*p == '*' || *p == '/' || *p == '^') {
            t.type = TOK_OP;
            t.op[0] = *p++;
            t.op[1] = '\0';
        } else if (*p == '(') {
            t.type = TOK_LP;
            p++;
        } else if (*p == ')') {
            t.type = TOK_RP;
            p++;
        } else {
            seterr("unexpected character '%c'", *p);
            return -1;
        }

        if (vec_push(out, t)) return -1;
        prev = t;
        prev_exists = 1;
    }
    return 0;
}

/* ---------- shunting-yard: infix -> RPN ---------- */

static int to_rpn(const Vec *in, Vec *out) {
    Vec st = {0};
    for (int i = 0; i < in->n; i++) {
        Token t = in->a[i];
        if (t.type == TOK_NUM || t.type == TOK_VAR) {
            if (vec_push(out, t)) goto fail;
        } else if (t.type == TOK_FUNC || t.type == TOK_LP) {
            if (vec_push(&st, t)) goto fail;
        } else if (t.type == TOK_RP) {
            int found = 0;
            while (st.n) {
                Token u = st.a[--st.n];
                if (u.type == TOK_LP) { found = 1; break; }
                if (vec_push(out, u)) goto fail;
            }
            if (!found) { seterr("unmatched ')'"); goto fail; }
            if (st.n && st.a[st.n - 1].type == TOK_FUNC) {
                if (vec_push(out, st.a[--st.n])) goto fail;
            }
        } else if (t.type == TOK_OP) {
            int tp = op_prec(&t);
            while (st.n) {
                Token *u = &st.a[st.n - 1];
                if (u->type != TOK_OP) break;
                if (is_op(&t, "^") && is_unary(u)) break;
                int up = op_prec(u);
                if (up > tp || (up == tp && is_left_assoc(&t))) {
                    if (vec_push(out, *u)) goto fail;
                    st.n--;
                } else {
                    break;
                }
            }
            if (vec_push(&st, t)) goto fail;
        }
    }
    while (st.n) {
        Token u = st.a[--st.n];
        if (u.type == TOK_LP) { seterr("unmatched '('"); goto fail; }
        if (vec_push(out, u)) goto fail;
    }
    vec_free(&st);
    return 0;
fail:
    vec_free(&st);
    return -1;
}

/* ---------- RPN evaluator, two public entries ---------- */

typedef struct {
    Vec rpn;
    int has_var;
} Expr;

static int eval_rpn(const Vec *rpn, double x, double *out) {
    double st[MAX_STACK];
    int sp = 0;
    for (int i = 0; i < rpn->n; i++) {
        const Token *t = &rpn->a[i];
        double a, b, r = 0;
        if (t->type == TOK_NUM || t->type == TOK_VAR) {
            if (sp >= MAX_STACK) { seterr("expression too complex"); return -1; }
            st[sp++] = (t->type == TOK_NUM) ? t->num : x;
        } else if (t->type == TOK_FUNC) {
            if (sp < 1) { seterr("missing operand for %s", t->op); return -1; }
            a = st[--sp];
            if (is_func(t, "sin")) r = sin(a);
            else if (is_func(t, "cos")) r = cos(a);
            else r = tan(a);
            if (sp >= MAX_STACK) { seterr("expression too complex"); return -1; }
            st[sp++] = r;
        } else if (t->type == TOK_OP) {
            if (is_unary(t)) {
                if (sp < 1) { seterr("missing operand for unary minus"); return -1; }
                st[sp - 1] = -st[sp - 1];
            } else {
                if (sp < 2) { seterr("missing operand for %s", t->op); return -1; }
                b = st[--sp];
                a = st[--sp];
                if (is_op(t, "+")) r = a + b;
                else if (is_op(t, "-")) r = a - b;
                else if (is_op(t, "*")) r = a * b;
                else if (is_op(t, "/")) {
                    if (b == 0.0) { seterr("division by zero"); return -1; }
                    r = a / b;
                } else {
                    r = pow(a, b);
                }
                if (sp >= MAX_STACK) { seterr("expression too complex"); return -1; }
                st[sp++] = r;
            }
        }
    }
    if (sp != 1) { seterr("invalid expression"); return -1; }
    *out = st[0];
    return 0;
}

static int expr_compile(Expr *e, const char *s) {
    Vec infix = {0};
    e->rpn.a = NULL;
    e->rpn.n = e->rpn.cap = 0;
    e->has_var = 0;
    if (lex(s, &infix, &e->has_var)) { vec_free(&infix); return -1; }
    if (infix.n == 0) { seterr("empty expression"); vec_free(&infix); return -1; }
    int rc = to_rpn(&infix, &e->rpn);
    vec_free(&infix);
    return rc;
}

static void expr_free(Expr *e) { vec_free(&e->rpn); }

static int expr_eval_const(const Expr *e, double *out) {
    if (e->has_var) { seterr("constant mode does not accept x"); return -1; }
    return eval_rpn(&e->rpn, 0.0, out);
}

static int expr_eval_at(const Expr *e, double x, double *out) {
    return eval_rpn(&e->rpn, x, out);
}

/* ---------- numerical algorithms ---------- */

static int derivative_numeric(const Expr *e, double x, double *out) {
    double p, m;
    if (expr_eval_at(e, x + DERIV_H, &p)) return -1;
    if (expr_eval_at(e, x - DERIV_H, &m)) return -1;
    *out = (p - m) / (2.0 * DERIV_H);
    return 0;
}

static int integral_trapezoid(const Expr *e, double a, double b, int n, double *out) {
    if (n <= 0) { seterr("interval count must be positive"); return -1; }
    double fa, fb, v, sum;
    if (expr_eval_at(e, a, &fa)) return -1;
    if (expr_eval_at(e, b, &fb)) return -1;
    sum = 0.5 * (fa + fb);
    for (int i = 1; i < n; i++) {
        double x = a + (b - a) * (double)i / n;
        if (expr_eval_at(e, x, &v)) return -1;
        sum += v;
    }
    *out = sum * (b - a) / n;
    return 0;
}

static int newton_solve(const Expr *e, double x0, double tol, int maxit,
                        double *root, int *iters) {
    double x = x0;
    for (int i = 0; i < maxit; i++) {
        double f, d;
        if (expr_eval_at(e, x, &f)) return -1;
        if (derivative_numeric(e, x, &d)) return -1;
        if (fabs(d) < 1e-12) {
            seterr("derivative too small, try another starting point");
            return -1;
        }
        double nx = x - f / d;
        if (fabs(nx - x) < tol) {
            *root = nx;
            *iters = i + 1;
            return 0;
        }
        x = nx;
    }
    seterr("no convergence in %d iterations", maxit);
    return -1;
}

/* ---------- interactive menu ---------- */

static void read_line(char *buf, size_t n) {
    if (!fgets(buf, n, stdin)) { buf[0] = '\0'; return; }
    size_t len = strlen(buf);
    while (len && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
        buf[--len] = '\0';
}

static int compile_from_prompt(Expr *e, int need_var, char *buf, size_t n) {
    printf("expression: ");
    read_line(buf, n);
    if (expr_compile(e, buf)) {
        printf("error: %s\n", errbuf);
        return -1;
    }
    if (need_var && !e->has_var) {
        seterr("this function must contain x");
        printf("error: %s\n", errbuf);
        expr_free(e);
        return -1;
    }
    return 0;
}

int main(void) {
    char line[MAX_SRC];
    for (;;) {
        printf("\n===== calculator =====\n");
        printf("1  constant expression\n");
        printf("2  derivative at a point\n");
        printf("3  definite integral\n");
        printf("4  newton root finding\n");
        printf("0  quit\n");
        printf("choice: ");
        read_line(line, sizeof line);
        int sel = atoi(line);
        if (sel == 0) break;
        if (sel < 1 || sel > 4) { printf("invalid choice\n"); continue; }

        Expr e;
        if (compile_from_prompt(&e, sel != 1, line, sizeof line)) continue;

        double v;
        if (sel == 1) {
            if (expr_eval_const(&e, &v) == 0)
                printf("result = %.10g\n", v);
            else
                printf("error: %s\n", errbuf);
        } else if (sel == 2) {
            double x;
            printf("x = ");
            read_line(line, sizeof line);
            if (sscanf(line, "%lf", &x) != 1) {
                printf("error: bad number\n");
            } else if (derivative_numeric(&e, x, &v) == 0) {
                printf("f'(%.6g) = %.10g\n", x, v);
            } else {
                printf("error: %s\n", errbuf);
            }
        } else if (sel == 3) {
            double a, b;
            int n;
            printf("a b intervals = ");
            read_line(line, sizeof line);
            if (sscanf(line, "%lf %lf %d", &a, &b, &n) != 3) {
                printf("error: expected a b n\n");
            } else if (integral_trapezoid(&e, a, b, n, &v) == 0) {
                printf("integral = %.10g\n", v);
            } else {
                printf("error: %s\n", errbuf);
            }
        } else {
            double x0, root;
            int iters;
            printf("initial guess = ");
            read_line(line, sizeof line);
            if (sscanf(line, "%lf", &x0) != 1) {
                printf("error: bad number\n");
            } else if (newton_solve(&e, x0, 1e-8, 100, &root, &iters) == 0) {
                printf("root = %.10g, iterations = %d\n", root, iters);
            } else {
                printf("error: %s\n", errbuf);
            }
        }
        expr_free(&e);
    }
    return 0;
}
