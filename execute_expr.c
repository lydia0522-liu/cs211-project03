// Public functions:
//   execute_expr()        - evaluates a unary or binary expression
//   execute_unary_expr()  - evaluates *p, &x, identifiers and literals
//
// Both return a heap-allocated struct RAM_VALUE (the caller frees it
// with ram_free_value()), or NULL after outputting a semantic error.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>
#include <assert.h>

#include "programgraph.h"
#include "ram.h"
#include "execute_expr.h"

// Outputs "**SEMANTIC ERROR: <msg> (line N)" and returns NULL so callers can write "return sem_error(...)".
static struct RAM_VALUE* sem_error(const char* msg, int line)
{
    printf("**SEMANTIC ERROR: %s (line %d)\n", msg, line);
    return NULL;
}

// The one error used for every unsupported binary expression
static struct RAM_VALUE* invalid_op_types(int line)
{
    return sem_error("invalid operator types", line);
}

// Allocates a zeroed RAM_VALUE of the given type.
static struct RAM_VALUE* new_value(int type)
{
    struct RAM_VALUE* v = (struct RAM_VALUE*)calloc(1, sizeof(struct RAM_VALUE));
    assert(v != NULL);
    v->value_type = type;
    return v;
}

// Creates an integer RAM_VALUE with the given value.
static struct RAM_VALUE* make_int(int x)
{
    struct RAM_VALUE* v = new_value(RAM_TYPE_INT);
    v->types.i = x;
    return v;
}

// Creates a real RAM_VALUE with the given value.
static struct RAM_VALUE* make_real(double x)
{
    struct RAM_VALUE* v = new_value(RAM_TYPE_REAL);
    v->types.d = x;
    return v;
}

// Creates a boolean RAM_VALUE, storing true as 1 and false as 0.
static struct RAM_VALUE* make_bool(bool x)
{
    struct RAM_VALUE* v = new_value(RAM_TYPE_BOOLEAN);
    v->types.i = x ? 1 : 0;
    return v;
}

// Creates a pointer RAM_VALUE storing a memory address.
static struct RAM_VALUE* make_ptr(int addr)
{
    struct RAM_VALUE* v = new_value(RAM_TYPE_PTR);
    v->types.i = addr;
    return v;
}

// Creates a RAM_VALUE representing None.
static struct RAM_VALUE* make_none(void)
{
    return new_value(RAM_TYPE_NONE);
}

// Makes a string value holding a private copy of s.
static struct RAM_VALUE* make_str(const char* s)
{
    struct RAM_VALUE* v = new_value(RAM_TYPE_STR);
    v->types.s = (char*)malloc(strlen(s) + 1);
    assert(v->types.s != NULL);
    strcpy(v->types.s, s);
    return v;
}


// ---------- unary expressions ----------

// Evaluates an element: identifier (looked up in memory), literal,
// True / False / None. Returns NULL if an identifier is undefined.
static struct RAM_VALUE* execute_element(
    struct ELEMENT* e, struct RAM* memory, int line)
{
    char msg[256];

    switch (e->element_type)
    {
    case ELEMENT_INT_LITERAL:
        return make_int(atoi(e->element_value));
    case ELEMENT_REAL_LITERAL:
        return make_real(atof(e->element_value));
    case ELEMENT_STR_LITERAL:
        return make_str(e->element_value);
    case ELEMENT_TRUE:
        return make_bool(true);
    case ELEMENT_FALSE:
        return make_bool(false);
    case ELEMENT_NONE:
        return make_none();
    case ELEMENT_IDENTIFIER:
    {
        struct RAM_VALUE* v = ram_read_cell_by_name(memory, e->element_value);
        if (v == NULL)
        {
            snprintf(msg, sizeof(msg), "name '%s' is not defined", e->element_value);
            return sem_error(msg, line);
        }
        return v;
    }
    }

    return sem_error("unknown element", line);
}


// Evaluates *p: p must exist, be of type RAM_TYPE_PTR, and hold a
// valid address (0 <= address < ram_size). Returns the value stored
// at that address, or NULL after a semantic error.
static struct RAM_VALUE* execute_deref(
    struct ELEMENT* e, struct RAM* memory, int line)
{
    struct RAM_VALUE* p = execute_element(e, memory, line);
    if (p == NULL)
        return NULL;

    if (p->value_type != RAM_TYPE_PTR)
    {
        ram_free_value(p);
        return sem_error("invalid type for pointer dereference", line);
    }

    int addr = p->types.i;
    ram_free_value(p);

    if (addr < 0 || addr >= ram_size(memory))
        return sem_error("invalid address for pointer dereference", line);

    struct RAM_VALUE* v = ram_read_cell_by_addr(memory, addr);
    if (v == NULL)
        return sem_error("invalid address for pointer dereference", line);

    return v;
}

// Evaluates &x: returns a RAM_TYPE_PTR holding x's address.
static struct RAM_VALUE* execute_address_of(
    struct ELEMENT* e, struct RAM* memory, int line)
{
    char msg[256];

    int addr = ram_get_addr(memory, e->element_value);
    if (addr < 0)
    {
        snprintf(msg, sizeof(msg), "name '%s' is not defined", e->element_value);
        return sem_error(msg, line);
    }

    return make_ptr(addr);
}

// Evaluates a unary expression: 123, x, &x or *p.
struct RAM_VALUE* execute_unary_expr(
    struct UNARY_EXPR* unary, struct RAM* memory, int line)
{
    assert(unary != NULL);

    if (unary->expr_type == UNARY_ADDRESS_OF)
        return execute_address_of(unary->element, memory, line);

    if (unary->expr_type == UNARY_PTR_DEREF)
        return execute_deref(unary->element, memory, line);

    return execute_element(unary->element, memory, line);
}


// ---------- binary expressions ----------

// True for ==, !=, <, <=, >, >=.
static bool is_comparison(int op)
{
    return op == OPERATOR_EQUAL || op == OPERATOR_NOT_EQUAL ||
        op == OPERATOR_LT || op == OPERATOR_LTE ||
        op == OPERATOR_GT || op == OPERATOR_GTE;
}


// Given a comparison operator and c (<0, 0, >0 meaning lhs <, ==, > rhs), returns the resulting bool value.
static struct RAM_VALUE* compare_op(int op, int c)
{
    switch (op)
    {
    case OPERATOR_EQUAL:     return make_bool(c == 0);
    case OPERATOR_NOT_EQUAL: return make_bool(c != 0);
    case OPERATOR_LT:        return make_bool(c < 0);
    case OPERATOR_LTE:       return make_bool(c <= 0);
    case OPERATOR_GT:        return make_bool(c > 0);
    case OPERATOR_GTE:       return make_bool(c >= 0);
    }
    return NULL;  // not reached: callers check is_comparison() first
}

// int op int => int (arithmetic) or bool (comparison).
static struct RAM_VALUE* eval_int_int(int a, int b, int op, int line)
{
    if (is_comparison(op))
        return compare_op(op, (a > b) - (a < b));

    switch (op)
    {
    case OPERATOR_PLUS:     return make_int(a + b);
    case OPERATOR_MINUS:    return make_int(a - b);
    case OPERATOR_ASTERISK: return make_int(a * b);
    case OPERATOR_POWER:    return make_int((int)pow((double)a, (double)b));
    case OPERATOR_DIV:
        if (b == 0)
            return sem_error("division by 0", line);
        return make_int(a / b);
    case OPERATOR_MOD:
        if (b == 0)
            return sem_error("modulus by 0", line);
        return make_int(a % b);
    }

    return invalid_op_types(line);
}

// Any int/real mix with at least one real => real (arithmetic) or bool (comparison). Uses fmod() for %.
static struct RAM_VALUE* eval_real(double a, double b, int op, int line)
{
    if (is_comparison(op))
        return compare_op(op, (a > b) - (a < b));

    switch (op)
    {
    case OPERATOR_PLUS:     return make_real(a + b);
    case OPERATOR_MINUS:    return make_real(a - b);
    case OPERATOR_ASTERISK: return make_real(a * b);
    case OPERATOR_POWER:    return make_real(pow(a, b));
    case OPERATOR_DIV:
        if (b == 0.0)
            return sem_error("division by 0", line);
        return make_real(a / b);
    case OPERATOR_MOD:
        if (b == 0.0)
            return sem_error("modulus by 0", line);
        return make_real(fmod(a, b));
    }

    return invalid_op_types(line);
}

// Returns true if the type is integer or real.
static bool is_number(int t)
{
    return t == RAM_TYPE_INT || t == RAM_TYPE_REAL;
}

// Converts an integer or real RAM_VALUE to a double.
static double as_double(struct RAM_VALUE* v)
{
    return (v->value_type == RAM_TYPE_INT) ? (double)v->types.i : v->types.d;
}


// Both operands are int or real: pick int or real arithmetic.
static struct RAM_VALUE* eval_numbers(
    struct RAM_VALUE* l, struct RAM_VALUE* r, int op, int line)
{
    if (l->value_type == RAM_TYPE_INT && r->value_type == RAM_TYPE_INT)
        return eval_int_int(l->types.i, r->types.i, op, line);

    return eval_real(as_double(l), as_double(r), op, line);
}

// str op str: + concatenates into newly allocated memory; the six comparisons use strcmp(). Anything else is invalid.
static struct RAM_VALUE* eval_strings(
    struct RAM_VALUE* l, struct RAM_VALUE* r, int op, int line)
{
    if (op == OPERATOR_PLUS)
    {
        struct RAM_VALUE* v = new_value(RAM_TYPE_STR);
        v->types.s = (char*)malloc(strlen(l->types.s) + strlen(r->types.s) + 1);
        assert(v->types.s != NULL);
        strcpy(v->types.s, l->types.s);
        strcat(v->types.s, r->types.s);
        return v;
    }

    if (is_comparison(op))
        return compare_op(op, strcmp(l->types.s, r->types.s));

    return invalid_op_types(line);
}

// ptr op int: + gives a ptr; == and != give a bool.
static struct RAM_VALUE* eval_ptr_int(
    struct RAM_VALUE* l, struct RAM_VALUE* r, int op, int line)
{
    int a = l->types.i;
    int b = r->types.i;

    if (op == OPERATOR_PLUS)
        return make_ptr(a + b);

    if (op == OPERATOR_EQUAL || op == OPERATOR_NOT_EQUAL)
        return compare_op(op, (a > b) - (a < b));

    return invalid_op_types(line);
}


// bool op bool: only == and != are allowed.
static struct RAM_VALUE* eval_bools(
    struct RAM_VALUE* l, struct RAM_VALUE* r, int op, int line)
{
    if (op == OPERATOR_EQUAL || op == OPERATOR_NOT_EQUAL)
        return compare_op(op, l->types.i - r->types.i);

    return invalid_op_types(line);
}

// ANY op None: only == and != are allowed. The result is true for  == only when both sides are None.
static struct RAM_VALUE* eval_none(
    struct RAM_VALUE* l, struct RAM_VALUE* r, int op, int line)
{
    if (op != OPERATOR_EQUAL && op != OPERATOR_NOT_EQUAL)
        return invalid_op_types(line);

    bool same = (l->value_type == RAM_TYPE_NONE &&
        r->value_type == RAM_TYPE_NONE);

    return make_bool(op == OPERATOR_EQUAL ? same : !same);
}

// Dispatches on the operand types. Any combination not supported, or an empty operator cell in the table, is "invalid operator types".
static struct RAM_VALUE* eval_binary(
    struct RAM_VALUE* l, struct RAM_VALUE* r, int op, int line)
{
    int lt = l->value_type;
    int rt = r->value_type;

    if (lt == RAM_TYPE_NONE || rt == RAM_TYPE_NONE)
        return eval_none(l, r, op, line);

    if (is_number(lt) && is_number(rt))
        return eval_numbers(l, r, op, line);

    if (lt == RAM_TYPE_STR && rt == RAM_TYPE_STR)
        return eval_strings(l, r, op, line);

    if (lt == RAM_TYPE_PTR && rt == RAM_TYPE_INT)
        return eval_ptr_int(l, r, op, line);

    if (lt == RAM_TYPE_BOOLEAN && rt == RAM_TYPE_BOOLEAN)
        return eval_bools(l, r, op, line);

    return invalid_op_types(line);  // e.g. 10 + "a string"
}


// Evaluates a unary or binary expression. A unary expression is
// returned as-is; for a binary expression both operands are
// evaluated, combined, and then freed.

struct RAM_VALUE* execute_expr(
    struct EXPR* expr, struct RAM* memory, int line)
{
    assert(expr != NULL);

    struct RAM_VALUE* lhs = execute_unary_expr(expr->lhs, memory, line);
    if (lhs == NULL)
        return NULL;

    if (!expr->isBinaryExpr)
        return lhs;

    struct RAM_VALUE* rhs = execute_unary_expr(expr->rhs, memory, line);
    if (rhs == NULL)
    {
        ram_free_value(lhs);
        return NULL;
    }

    struct RAM_VALUE* result = eval_binary(lhs, rhs, expr->operator_type, line);

    ram_free_value(lhs);
    ram_free_value(rhs);
    return result;
}