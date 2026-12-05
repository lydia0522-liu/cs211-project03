#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>

#include "programgraph.h"
#include "ram.h"
#include "execute_stmt.h"
#include "execute_expr.h"


//
// Helper functions (private to this file):
//

//
// new_ram_value
//
// Allocates a RAM_VALUE on the heap so it can be returned
// the same way execute_expr() returns values (the caller
// eventually frees it with ram_free_value()). If the type
// is a string, a private copy of s is made.
//
static struct RAM_VALUE* new_ram_value(int value_type, int i, double d, char* s)
{
  struct RAM_VALUE* value = malloc(sizeof(struct RAM_VALUE));
  assert(value != NULL);

  value->value_type = value_type;

  if (value_type == RAM_TYPE_REAL)
  {
    value->types.d = d;
  }
  else if (value_type == RAM_TYPE_STR)
  {
    value->types.s = malloc(strlen(s) + 1);
    assert(value->types.s != NULL);
    strcpy(value->types.s, s);
  }
  else
  {
    value->types.i = i;
  }

  return value;
}


//
// is_zero_string
//
// Returns true if s is a non-empty string made of only '0'
// characters, e.g. "0" or "000". When allow_dot is true a
// single '.' is also allowed, e.g. "0.0" for float(). This
// is the special case where atoi()/atof() return 0 but the
// conversion did NOT fail.
//
static bool is_zero_string(char* s, bool allow_dot)
{
  bool saw_zero = false;
  bool saw_dot = false;

  for (int i = 0; s[i] != '\0'; i++)
  {
    if (s[i] == '0')
    {
      saw_zero = true;
    }
    else if (s[i] == '.' && allow_dot && !saw_dot)
    {
      saw_dot = true;
    }
    else
    {
      return false;
    }
  }

  return saw_zero;
}


//
// execute_input_function
//
// Executes input("prompt"): outputs the prompt (no newline),
// reads one entire line of keyboard input, removes the
// end-of-line character(s) \r and/or \n, and returns the
// line as a string value.
//
static struct RAM_VALUE* execute_input_function(struct ELEMENT* parameter)
{
  // Output the prompt, if any (no EOLN character is output):
  if (parameter != NULL)
  {
    printf("%s", parameter->element_value);
  }

  // Read the line one char at a time, growing the buffer as needed:
  int capacity = 64;
  int length = 0;
  char* line = malloc(capacity);
  assert(line != NULL);

  int c = getchar();
  while (c != EOF && c != '\n')
  {
    if (c != '\r')  // drop \r so Windows line endings work too
    {
      if (length + 1 >= capacity)
      {
        capacity *= 2;
        line = realloc(line, capacity);
        assert(line != NULL);
      }
      line[length] = (char) c;
      length++;
    }
    c = getchar();
  }
  line[length] = '\0';

  struct RAM_VALUE* result = new_ram_value(RAM_TYPE_STR, 0, 0.0, line);

  free(line);
  return result;
}


//
// execute_conversion_function
//
// Executes int(s) or float(s), where s is a string variable
// (a string literal is also accepted). Uses atoi()/atof();
// if they return 0 and the string is not "0" / "00" / ...,
// the conversion failed and an error is output. Returns
// NULL if a semantic error occurs.
//
static struct RAM_VALUE* execute_conversion_function(
  struct ELEMENT* parameter, struct RAM* memory, bool to_int, int line)
{
  if (parameter == NULL)
  {
    printf("**SEMANTIC ERROR: conversion failed (line %d)\n", line);
    return NULL;
  }

  // Obtain the string to convert:
  struct RAM_VALUE* source = NULL;
  char* str = NULL;

  if (parameter->element_type == ELEMENT_IDENTIFIER)
  {
    source = ram_read_cell_by_name(memory, parameter->element_value);

    if (source == NULL)
    {
      printf("**SEMANTIC ERROR: name '%s' is not defined (line %d)\n",
            parameter->element_value, line);
      return NULL;
    }

    if (source->value_type == RAM_TYPE_STR)
    {
      str = source->types.s;
    }
  }
  else if (parameter->element_type == ELEMENT_STR_LITERAL)
  {
    str = parameter->element_value;
  }

  // Not a string => nothing we can convert:
  if (str == NULL)
  {
    printf("**SEMANTIC ERROR: conversion failed (line %d)\n", line);
    if (source != NULL)
      ram_free_value(source);
    return NULL;
  }

  struct RAM_VALUE* result = NULL;

  if (to_int)
  {
    int i = atoi(str);
    if (i != 0 || is_zero_string(str, false))
      result = new_ram_value(RAM_TYPE_INT, i, 0.0, NULL);
  }
  else
  {
    double d = atof(str);
    if (d != 0.0 || is_zero_string(str, true))
      result = new_ram_value(RAM_TYPE_REAL, 0, d, NULL);
  }

  if (result == NULL)
  {
    printf("**SEMANTIC ERROR: conversion failed (line %d)\n", line);
  }

  if (source != NULL)
    ram_free_value(source);

  return result;
}


//
// execute_function_call_value
//
// Executes a function call that appears on the RHS of an
// assignment: input(), int(), or float(). Any other function
// name is an error. Returns NULL if a semantic error occurs.
//
static struct RAM_VALUE* execute_function_call_value(
  struct FUNCTION_CALL* call, struct RAM* memory, int line)
{
  assert(call != NULL);

  char* name = call->function_name;

  if (strcmp(name, "input") == 0)
  {
    return execute_input_function(call->parameter);
  }
  else if (strcmp(name, "int") == 0)
  {
    return execute_conversion_function(call->parameter, memory, true, line);
  }
  else if (strcmp(name, "float") == 0)
  {
    return execute_conversion_function(call->parameter, memory, false, line);
  }

  printf("**SEMANTIC ERROR: unknown function (line %d)\n", line);
  return NULL;
}


//
// write_through_pointer
//
// Handles the LHS of "*p = value": checks that p exists, that
// p is of type RAM_TYPE_PTR, and that the address it holds is
// valid (0 <= address < ram_size). If so, writes value into
// that address. Returns false if a semantic error occurs.
//
static bool write_through_pointer(
  char* var_name, struct RAM_VALUE* value, struct RAM* memory, int line)
{
  struct RAM_VALUE* ptr = ram_read_cell_by_name(memory, var_name);

  if (ptr == NULL)
  {
    printf("**SEMANTIC ERROR: name '%s' is not defined (line %d)\n",
          var_name, line);
    return false;
  }

  if (ptr->value_type != RAM_TYPE_PTR)
  {
    printf("**SEMANTIC ERROR: invalid type for pointer dereference (line %d)\n",
          line);
    ram_free_value(ptr);
    return false;
  }

  int address = ptr->types.i;
  ram_free_value(ptr);

  if (address < 0 || address >= ram_size(memory))
  {
    printf("**SEMANTIC ERROR: invalid address for pointer dereference (line %d)\n",
          line);
    return false;
  }

  ram_write_cell_by_addr(memory, *value, address);
  return true;
}


//
// Public functions:
//

//
// execute_assignment_stmt
//
// Executes an assignment statement of the form
//    x = <value>    or    *p = <value>
// where <value> is either an expression (evaluated by
// execute_expr) or a call to input(), int(), or float().
// Returns false if a semantic error occurs.
//
bool execute_assignment_stmt(struct STMT* cur, struct RAM* memory)
{
  assert(cur != NULL);
  assert(memory != NULL);
  assert(cur->stmt_type == STMT_ASSIGNMENT);

  //
  // grab variable name being assigned to:
  //
  char* var_name = cur->types.assignment->var_name;

  //
  // now work through RHS of assignment to
  // obtain the value:
  //
  struct VALUE* rhs = cur->types.assignment->rhs;

  assert(rhs != NULL);
  assert(var_name != NULL);

  struct RAM_VALUE* value = NULL;

  if (rhs->value_type == VALUE_EXPR)
  {
    // unary / binary expression => let execute_expr() do the work:
    value = execute_expr(rhs->types.expr, memory, cur->line);
  }
  else
  {
    assert(rhs->value_type == VALUE_FUNCTION_CALL);

    // input(), int() or float():
    value = execute_function_call_value(rhs->types.function_call,
                                        memory, cur->line);
  }

  // semantic error already reported:
  if (value == NULL)
  {
    return false;
  }

  //
  // perform the assignment by writing the value
  // to memory with the variable name defined by
  // var_name (or, for *p = ..., to the memory
  // address stored in p):
  //
  bool success = true;

  if (cur->types.assignment->isPtrDeref)
  {
    success = write_through_pointer(var_name, value, memory, cur->line);
  }
  else
  {
    ram_write_cell_by_name(memory, *value, var_name);
  }

  // RAM keeps its own copy, so free ours:
  ram_free_value(value);

  return success;
}


bool execute_print_function(struct STMT* cur, struct RAM* memory)
{
  assert(cur != NULL);
  assert(memory != NULL);
  assert(cur->stmt_type == STMT_FUNCTION_CALL);

  struct STMT_FUNCTION_CALL* call = cur->types.function_call;

  // print is the only function allowed as a statement by itself:
  if (strcmp(call->function_name, "print") != 0)
  {
    printf("**SEMANTIC ERROR: unknown function (line %d)\n", cur->line);
    return false;
  }

  // print() with no parameter:
  if (call->parameter == NULL)
  {
    printf("\n");
    return true;
  }

  struct ELEMENT* element = call->parameter;
  char* value = element->element_value;

  if (element->element_type == ELEMENT_INT_LITERAL)
  {
    printf("%d\n", atoi(value));
  }
  else if (element->element_type == ELEMENT_REAL_LITERAL)
  {
    printf("%f\n", atof(value));
  }
  else if (element->element_type == ELEMENT_STR_LITERAL)
  {
    printf("%s\n", value);
  }
  else if (element->element_type == ELEMENT_TRUE)
  {
    printf("True\n");
  }
  else if (element->element_type == ELEMENT_FALSE)
  {
    printf("False\n");
  }
  else if (element->element_type == ELEMENT_NONE)
  {
    printf("None\n");
  }
  else if (element->element_type == ELEMENT_IDENTIFIER)
  {
    // Read the variable value from RAM:
    struct RAM_VALUE* ram_value =
      ram_read_cell_by_name(memory, value);

    // Handle an undefined variable:
    if (ram_value == NULL)
    {
      printf("**SEMANTIC ERROR: name '%s' is not defined (line %d)\n",
            value, cur->line);
      return false;
    }

    // Print the value based on its RAM type:
    if (ram_value->value_type == RAM_TYPE_INT)
    {
      printf("%d\n", ram_value->types.i);
    }
    else if (ram_value->value_type == RAM_TYPE_REAL)
    {
      printf("%f\n", ram_value->types.d);
    }
    else if (ram_value->value_type == RAM_TYPE_STR)
    {
      printf("%s\n", ram_value->types.s);
    }
    else if (ram_value->value_type == RAM_TYPE_PTR)
    {
      printf("%d\n", ram_value->types.i);
    }
    else if (ram_value->value_type == RAM_TYPE_BOOLEAN)
    {
      printf("%s\n", ram_value->types.i ? "True" : "False");
    }
    else if (ram_value->value_type == RAM_TYPE_NONE)
    {
      printf("None\n");
    }

    // Free the copied RAM value:
    ram_free_value(ram_value);
  }
  return true;
}