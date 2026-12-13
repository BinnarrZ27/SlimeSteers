#include "core.h"
int main(void){
 for(int r=180;r<=540;r+=90)for(int sign=-1;sign<=1;sign+=2)for(int mode=0;mode<4;mode++){
 Config c={.gain=sign*900.f/r,.power=1,.limit=1,.gas=1,.brake=1,.gas_full=1,.brake_full=1,.gas_curve=1,.brake_curve=1,.cross=mode&1,.anti=.07f,.micro=(mode&2)!=0,.strength=100,.width=100};
 Gate g={0};
 for(int i=0;i<65536;i++){
 Values v=steer((Values){sign*(i-32768)/32768.f,i/65535.f,1.f-i/65535.f},c,&g,1+i*2000ull);
 fwrite(&v,sizeof v,1,stdout);}
 }}
