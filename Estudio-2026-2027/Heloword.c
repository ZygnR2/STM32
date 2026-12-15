#include<stdio.h>
#include<stm32f4xx.h>

void SystemInit(){
 
}

int fputc(int ch,FILE *f){
	return ITM_SendChar(ch); 

}	
	
int main(){
	
	printf("\nHola mundo");
	
	while(1);
		
}