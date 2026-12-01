#include<stdio.h>
typedef enum{C,X,OP,LP,RP,FN}tokentype;
typedef struct {
    tokentype type;
    double value;
    node* node0;
    node* node1,* node2;
}node;
int main(){

}