/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <isa.h>
#include <memory/vaddr.h>
/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <regex.h>

enum {
  TK_NOTYPE = 256, TK_EQ,TK_PLUS, TK_MINUS, TK_MULTIPLY, 
  TK_DIVIDE, TK_LPAREN, TK_RPAREN, TK_NUM, TK_HEXNUM, 
  TK_REG, TK_DEREF,TK_NE,

  /* TODO: Add more token types */

};

static struct rule {
  const char *regex;
  int token_type;
} rules[] = {

  /* TODO: Add more rules.
   * Pay attention to the precedence level of different rules.
   */

  {" +", TK_NOTYPE},    // spaces
  {"\\+", TK_PLUS},         // plus
  {"==", TK_EQ},        // equal
  {"-", TK_MINUS},      // minus
  {"\\*", TK_MULTIPLY}, // multiply
  {"/", TK_DIVIDE},     // divide
  {"\\(", TK_LPAREN},   // left parenthesis
  {"\\)", TK_RPAREN},   // right parenthesis
  {"0[xX][0-9a-fA-F]+", TK_HEXNUM}, // hex number
  {"[0-9]+", TK_NUM},   // decimal number
  {"\\$[a-zA-Z][a-zA-Z0-9]*", TK_REG}, // register
  {"\\$[0-9]+", TK_REG}, // register
  {"\\*", TK_DEREF},    // dereference
  {"\\!=", TK_NE}, // not equal
};

#define NR_REGEX ARRLEN(rules)

static regex_t re[NR_REGEX] = {};

/* Rules are used for many times.
 * Therefore we compile them only once before any usage.
 */
void init_regex() {
  int i;
  char error_msg[128];
  int ret;

  for (i = 0; i < NR_REGEX; i ++) {
    ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
    if (ret != 0) {
      regerror(ret, &re[i], error_msg, 128);
      panic("regex compilation failed: %s\n%s", error_msg, rules[i].regex);
    }
  }
}

typedef struct token {
  int type;
  char str[32];
} Token;

static Token tokens[32] __attribute__((used)) = {};
static int nr_token __attribute__((used))  = 0;

static bool make_token(char *e) {
  int position = 0;
  int i;
  regmatch_t pmatch;

  nr_token = 0;

  while (e[position] != '\0') {
    /* Try all rules one by one. */
    for (i = 0; i < NR_REGEX; i ++) {
      if (regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
        char *substr_start = e + position;
        int substr_len = pmatch.rm_eo;

        Log("match rules[%d] = \"%s\" at position %d with len %d: %.*s",
            i, rules[i].regex, position, substr_len, substr_len, substr_start);

        position += substr_len;

        /* TODO: Now a new token is recognized with rules[i]. Add codes
         * to record the token in the array `tokens'. For certain types
         * of tokens, some extra actions should be performed.
         */

        switch (rules[i].token_type) {
          case TK_NOTYPE: break;
          case TK_NUM:
            tokens[nr_token].type = TK_NUM;
            strncpy(tokens[nr_token].str, substr_start, substr_len);
            tokens[nr_token].str[substr_len] = '\0';
            nr_token ++;
            break;
          case TK_HEXNUM:
            tokens[nr_token].type = TK_HEXNUM;
            strncpy(tokens[nr_token].str, substr_start, substr_len);
            tokens[nr_token].str[substr_len] = '\0';
            nr_token ++;
            break;
          case TK_REG:
            printf("Register token: %.*s\n", substr_len, substr_start);
            tokens[nr_token].type = TK_REG;
            strncpy(tokens[nr_token].str, substr_start, substr_len);
            tokens[nr_token].str[substr_len] = '\0';
            nr_token ++;
            break;
          case TK_PLUS:
            tokens[nr_token].type = TK_PLUS;
            nr_token ++;
            break;
          case TK_MINUS:
            tokens[nr_token].type = TK_MINUS;
            nr_token ++;
            break;
          case TK_MULTIPLY:
            if (nr_token == 0 || (tokens[nr_token - 1].type != TK_NUM && tokens[nr_token - 1].type != TK_HEXNUM && tokens[nr_token - 1].type != TK_REG && tokens[nr_token - 1].type != TK_RPAREN)) {
              tokens[nr_token].type = TK_DEREF;
              printf("Dereference token: %.*s\n", substr_len, substr_start);
            } else {
              tokens[nr_token].type = TK_MULTIPLY;
            }
            nr_token ++;
            break;
          case TK_DIVIDE:
            tokens[nr_token].type = TK_DIVIDE;
            nr_token ++;
            break;
          case TK_EQ:
            tokens[nr_token].type = TK_EQ;
            nr_token ++;
            break;
          case TK_LPAREN:
            tokens[nr_token].type = TK_LPAREN;
            nr_token ++;
            break;
          case TK_RPAREN: 
            tokens[nr_token].type = TK_RPAREN;
              nr_token ++;
              break;
          // case TK_DEREF:
          //   tokens[nr_token].type = TK_DEREF;
          //   strncpy(tokens[nr_token].str, substr_start, substr_len);
          //   tokens[nr_token].str[substr_len] = '\0';
          //   nr_token ++;
          //   break;
          default: 
            printf("error: unknown token %s\n", tokens[nr_token].str);
        }

        break;
      }
    }

    if (i == NR_REGEX) {
      printf("no match at position %d\n%s\n%*.s^\n", position, e, position, "");
      return false;
    }
  }

  return true;
}

bool check_parentheses(int p, int q){
  if(tokens[p].type != TK_LPAREN || tokens[q].type != TK_RPAREN){
    return false;
  }
  int count = 0;
  for(int i = p + 1; i < q; i++){
    if(tokens[i].type == TK_LPAREN){
      count++;
    }
    else if(tokens[i].type == TK_RPAREN){
      if(count == 0){
        return false;
      }
      count--;
    }
  }
  return count == 0;
}

int find_main_operator(int p, int q, bool *success){
  int op = -1;
  int min_priority = 100;
  int count = 0;
  for(int i = p; i <= q; i++){
    if(tokens[i].type == TK_LPAREN){
      count++;
    }
    else if(tokens[i].type == TK_RPAREN){
      count--;
    }
    else if(count == 0){
      int priority = -1;
      switch(tokens[i].type){
        case TK_PLUS:
        case TK_MINUS:
          priority = 1;
          break;
        case TK_MULTIPLY:
        case TK_DIVIDE:
          priority = 2;
          break;
        case TK_EQ:
          priority = 0;
          break;
        default:
          Log("Unknown operator: %s\n", tokens[i].str);
          *success = false;
          return 0;
      }
      if(priority != -1 && priority <= min_priority){
        min_priority = priority;
        op = i;
      }
    }
  }
  return op;
}

int eval(int p, int q, bool *success){
  if(p > q){
    printf("p=%d, q=%d\n", p, q);
    *success = false;
    Log("Bad expression\n");
    return 0;
  }
  else if(p == q){
    if(tokens[p].type == TK_NUM){
      return atoi(tokens[p].str);
    }
    else if(tokens[p].type == TK_HEXNUM){
      return strtol(tokens[p].str, NULL, 16);
    }
    else if(tokens[p].type == TK_REG){
      bool success;
      int val = (int)isa_reg_str2val(tokens[p].str, &success);
      //make sure the type is valid
      if(!success){
        printf("Bad register name: %s\n", tokens[p].str);
        return 0;
      }
      return val;
    }
    else{
      Log("Bad expression\n");
      *success = false;
      return 0;
    }
  }
  else if(check_parentheses(p, q) == true){
    return eval(p + 1, q - 1, success);
  }else if(tokens[p].type == TK_DEREF){
      bool success;
      int addr = eval(p + 1, q, &success);
      p+=2;
      if(!success){
        Log("Bad address: %s\n", tokens[p].str);
        return 0;
      }
      return (int)vaddr_read(addr, 4);
    }
  else{
    int op = find_main_operator(p, q, success);
    if (success == NULL || !*success) {
      Log("Bad expression\n");
      return 0;
    }    
    int val1 = eval(p, op - 1, success);
    int val2 = eval(op + 1, q, success);
    if(!*success){
      return 0;
    }
    switch(tokens[op].type){
      case TK_PLUS:
        return val1 + val2;
      case TK_MINUS:
        return val1 - val2;
      case TK_MULTIPLY:
        return val1 * val2;
      case TK_DIVIDE:
        return val1 / val2;
      case TK_EQ:
        return val1 == val2;
      case TK_NE:
        return val1 != val2;
      default:
        *success = false;
        Log("Bad expression\n");
        return 0;
    }
  }
}




word_t expr(char *e, bool *success) {
  if (!make_token(e)) {
    *success = false;
    return 0;
  }
  return eval(0, nr_token - 1, success);
}
