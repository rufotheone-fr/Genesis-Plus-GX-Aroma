#include <assert.h>
#include <stdio.h>
#include <string.h>
static int fail_install;
static int test_rename(const char *from,const char *to)
{
    FILE *f=fopen(to,"rb");
    if (f) { fclose(f); return -1; } /* Wii U: no replacement */
    if (fail_install && strstr(from,".tmp")) return -1;
    return rename(from,to);
}
#define rename test_rename
#include "../wiiu/controller_store.c"
#undef rename

static controller_prefs_t a,b,loaded;
static void damage(const char *path,const char *text)
{
    FILE *f=fopen(path,"wb");
    assert(f && fputs(text,f)>=0 && !fclose(f));
}

int main(void)
{
    remove(FILE_NAME);
    remove(BACKUP);
    controller_defaults(&a);
    assert(controller_read(&loaded)==0 && !memcmp(&loaded,&a,sizeof(a)));
    a.players[0]=4;
    a.players[1]=0;
    a.second=2;
    a.system[0][1]=8;
    a.type[0][1]=3;
    a.system[1][0]=1;
    a.type[1][0]=1;
    a.system[2][1]=1;
    a.type[2][1]=2;
    a.map[4][PAD_PRO][SEGA_PAD_6B].lines[0]=0x70;
    a.map[4][PAD_PRO][SEGA_PAD_6B].lines[23]=0x40;
    a.aim[4][PAD_PRO][8].dx=-32;
    assert(controller_write(&a));
    assert(controller_read(&loaded)==1 && !memcmp(&a,&loaded,sizeof(a)));
    assert(loaded.map[4][PAD_CLASSIC][3].lines[0]!=0x70);
    assert(loaded.map[4][PAD_PRO][2].lines[0]!=0x70);
    assert(loaded.aim[3][PAD_PRO][8].dx==0);
#define REJECT(field,value) do { b=a; b.field=value; assert(!controller_write(&b)); \
    assert(controller_read(&loaded)==1 && !memcmp(&a,&loaded,sizeof(a))); } while (0)
    REJECT(players[0],5);
    REJECT(players[1],4);
    REJECT(system[1][0],3);
    REJECT(type[1][0],2);
    REJECT(map[0][0][1].lines[0],4096);
    REJECT(aim[4][PAD_PRO][8].dead,32767);
    REJECT(aim[4][PAD_PRO][8].cursor,2);
    b=a;
    b.players[0]=3;
    fail_install=1;
    assert(!controller_write(&b));
    assert(controller_read(&loaded)==1 && !memcmp(&loaded,&a,sizeof(a)));
    fail_install=0;
    assert(controller_write(&b));
    damage(FILE_NAME,"controllers.version=1\nplayers=3,0\n");
    assert(controller_read(&loaded)==2 && !memcmp(&loaded,&a,sizeof(a)));
    assert(controller_write(&b));
    FILE *f=fopen(FILE_NAME,"r+b");
    assert(f && !fseek(f,30,SEEK_SET) && fputc('1',f)!=EOF && !fclose(f));
    assert(controller_read(&loaded)==2 && !memcmp(&loaded,&a,sizeof(a)));
    damage(FILE_NAME,"controllers.version=1\nplayers=99,0\n");
    damage(BACKUP,"controllers.version=1\nplayers=99999999999999999,0\n");
    controller_defaults(&a);
    assert(controller_read(&loaded)==-1 && !memcmp(&loaded,&a,sizeof(a)));
    remove(FILE_NAME);
    remove(BACKUP);
    puts("OK: controller roundtrip, profiles, invalid values, corruption, backup, rollback");
}
