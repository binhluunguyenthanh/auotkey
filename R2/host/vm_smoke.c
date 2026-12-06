/* Build with the QuickJS-NG sources fetched by the ESP-IDF build. No firmware
 * or BLE stack is loaded here. The deterministic port is a host fixture. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "quickjs.h"
static int evaluate(JSContext *c,const char *src,size_t len){
    JSValue v=JS_Eval(c,src,len,"fixture",JS_EVAL_TYPE_GLOBAL);
    if(JS_IsException(v)){
        JSValue e=JS_GetException(c);
        const char *message=JS_ToCString(c,e);
        fprintf(stderr,"QuickJS fixture: %s\n",message?message:"error");
        JS_FreeCString(c,message);JS_FreeValue(c,e);return 0;
    }
    JS_FreeValue(c,v);return 1;
}
int main(int argc,char **argv){
    if(argc!=2)return 2;
    FILE *f=fopen(argv[1],"rb");if(!f)return 2;
    fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);char *src=malloc((size_t)size+1);
    if(!src || fread(src,1,size,f)!=(size_t)size)return 2;
    src[size]=0;fclose(f);
    JSRuntime *rt=JS_NewRuntime();JSContext *c=JS_NewContext(rt);
    // ESP worker gives QuickJS 48 KiB of stack.
    JS_SetMaxStackSize(rt,48*1024);
    const char *pre="let db=null;globalThis.AKL={factory:()=>null,active:()=>true,legacy:()=>false,load:()=>db,save:s=>{db=s},now:()=>100,random:n=>Uint8Array.from({length:n},(_,i)=>i+1).buffer,derive:()=>new Uint8Array(80).fill(1).buffer};";
    const char *test="if(aklEvent('identity','0','','').length!==87)throw Error('identity');"
        "let denied=false;try{aklEvent('window','0','','');}catch(e){denied=true;}"
        "if(!denied || !aklEvent('BLE','1','a201','').startsWith('a28104'))throw Error('factory gate');";
    int ok=evaluate(c,pre,strlen(pre)) && evaluate(c,src,size) && evaluate(c,test,strlen(test));
    free(src);JS_FreeContext(c);JS_FreeRuntime(rt);
    if(ok)puts("PASS firmware JS bundle on QuickJS-NG: cold start, ECU identity, missing factory verifier refused, BLE info");
    return !ok;
}
