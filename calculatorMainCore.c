#include<stdio.h>
#include<stdlib.h>
#define MAX_STACK 1000
typedef enum{C,X,OP,FN,LP,RP,ERR}tokentype;//数，变量，操作符，函数，左括号，右括号, 错误
typedef struct {
    tokentype type;
    double num;
    char name[8];
    int prec;
} Token;


//堆栈相关函数----------------
Token stack[MAX_STACK];//词的堆栈
int stack_n=-1;
int push(Token t)//入栈（token）
{
    if(stack_n >= MAX_STACK-1){//爆内存
        printf("memory full");
        return -1;
    }
    stack[stack_n]=t;
    stack_n++;
    return 0;
}
Token pop(){//出栈
    if(stack_n==-1){
        printf("empty stack can not pop");
        Token a={ERR};
    }
    stack_n--;
    return stack[stack_n+1];
}
//----------------------------
//计算相关函数
double calculate(char expression[],double x){

}

int main(){
    while(1){
        printf("CALCULATOR:\n"
                "1.constant expression\n"
                "2.derivative at a point\n"
                "3.definite integral\n"
                "4.solve x");
        int mode;//模式
        char expression[2000]={0};
        scanf("%d",&mode);
        switch(mode){
            case 1:
            printf("Input Expression:");
            fgets(expression, 2000, stdin);

            break;
            case 2:
            break;
            case 3:
            break;
            case 4:
            break;
            default:
            printf("Wrong number");
            break;
    }
}
}