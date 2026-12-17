#include "controller_store.h"
#include "storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#ifdef PAD_HOST_TEST
#define FILE_NAME "build/controllers-test.ini"
#else
#define DIR STORAGE_ROOT "genplusgx/config/controllers"
#define FILE_NAME DIR "/profiles.ini"
#endif
#define TEMP_FILE FILE_NAME ".tmp"
#define BACKUP FILE_NAME ".bak"

controller_prefs_t controller_prefs;
const aim_config_t aim_defaults={100,6553,0,0,0,0,1,1};
static controller_prefs_t scratch;
static const int systems[]={2,3,4,5,7,8,9,10};
#define EACH_PROFILE for (int c=0;c<WIIU_PHYSICAL_COUNT;c++) for (int f=0;f<PAD_FAMILIES;f++)

void controller_defaults(controller_prefs_t *p)
{
    memset(p,0,sizeof(*p));
    p->players[1]=WIIU_CONTROLLER_AUTO;
    p->second=-1;
    EACH_PROFILE {
        for (int m=1;m<SEGA_PAD_COUNT;m++) p->map[c][f][m]=pad_defaults(f);
        for (int s=0;s<PREF_SYSTEMS;s++) p->aim[c][f][s]=aim_defaults;
    }
}

typedef struct { FILE *file; int reading; uint32_t hash; } codec_t;

/* Exact keys, order, field count and decimal integers. Hash covers the full payload. */
static int record(codec_t *io,const char *key,int *values,int n)
{
    char line[256];
    if (io->reading) {
        size_t used=0;
        int ch;
        do {
            ch=fgetc(io->file);
            if (ch<=0 || used>=sizeof(line)-1) return 0;
            line[used++]=(char)ch;
        } while (ch!='\n');
        line[used]=0;
        size_t k=strlen(key);
        if (strncmp(line,key,k) || line[k]!='=') return 0;
        char *pos=line+k+1;
        for (int i=0;i<n;i++) {
            char *end;
            errno=0;
            long value=strtol(pos,&end,10);
            if (errno || end==pos || value< -32768 || value>65535 ||
                *end!=(i==n-1?'\n':',')) return 0;
            values[i]=(int)value;
            pos=end+1;
        }
    } else {
        int len=snprintf(line,sizeof(line),"%s=",key);
        for (int i=0;i<n;i++) {
            if (len<0 || len>=(int)sizeof(line)-9) return 0;
            len+=snprintf(line+len,sizeof(line)-len,"%d%c",values[i],i==n-1?'\n':',');
        }
        if (fputs(line,io->file)<0) return 0;
    }
    for (unsigned char *b=(unsigned char *)line;*b;b++)
        io->hash=(io->hash ^ *b)*16777619u;
    return 1;
}

static int transfer(codec_t *io,controller_prefs_t *p)
{
    int version=1;
    if (!record(io,"controllers.version",&version,1) || version!=1) return 0;
    if (!record(io,"players",p->players,2) || !record(io,"justifier2",&p->second,1)) return 0;
    int a=p->players[0], b=p->players[1];
    if (a< -1 || b< -2 || a>=WIIU_PHYSICAL_COUNT || b>=WIIU_PHYSICAL_COUNT ||
        (a>=0 && a==b) || p->second< -1 || p->second>=WIIU_PHYSICAL_COUNT) return 0;
    char key[64];
    for (int bank=0;bank<3;bank++) {
        int md=bank==1;
        if (!record(io,md?"md.devices":bank?"gg_sg.devices":"sms.devices",p->system[bank],2) ||
            !record(io,md?"md.pads":bank?"gg_sg.pads":"sms.pads",p->type[bank],2)) return 0;
        for (int i=0;i<2;i++) {
            int sys=p->system[bank][i], type=p->type[bank][i];
            if (bank==2 && sys>1) return 0;
            if (sys && !aim_allowed(md,i,sys,p->system[bank][1-i])) return 0;
            if (type<0 || type>3 || (!sys && type) || (sys && type!=3 && (md ? type==2 : type!=2))) return 0;
        }
    }
    EACH_PROFILE {
        for (int m=1;m<SEGA_PAD_COUNT;m++) {
            int v[PAD_SOURCES];
            pad_mapping_t *map=&p->map[c][f][m];
            for (int i=0;i<PAD_SOURCES;i++) v[i]=map->lines[i];
            snprintf(key,sizeof(key),"map.%d.%d.%d",c,f,m);
            if (!record(io,key,v,PAD_SOURCES)) return 0;
            for (int i=0;i<PAD_SOURCES;i++) {
                if (v[i]<0 || v[i]>4095) return 0;
                map->lines[i]=v[i];
            }
        }
        for (unsigned j=0;j<sizeof(systems)/sizeof(*systems);j++) {
            int s=systems[j];
            aim_config_t *cfg=&p->aim[c][f][s];
            int v[]={cfg->speed,cfg->dead,cfg->invert_x,cfg->invert_y,cfg->dx,cfg->dy,cfg->cursor,cfg->touch};
            snprintf(key,sizeof(key),"aim.%d.%d.%d",c,f,s);
            if (!record(io,key,v,8) || v[0]<10 || v[0]>300 || (unsigned)v[1]>16384 ||
                (unsigned)v[2]>1 || (unsigned)v[3]>1 || v[4]<-64 || v[4]>64 ||
                v[5]<-64 || v[5]>64 || (unsigned)v[6]>1 || (unsigned)v[7]>1) return 0;
            *cfg=(aim_config_t){v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7]};
        }
    }
    uint32_t expected=io->hash;
    int sum[]={expected>>16,expected&65535};
    return record(io,"checksum",sum,2) && sum[0]==(int)(expected>>16) &&
           sum[1]==(int)(expected&65535);
}

/* Distinguish invalid contents from an unreadable card. */
static int read_file(const char *path)
{
    FILE *f=fopen(path,"rb");
    if (!f) return errno==ENOENT ? 0 : -1;
    controller_defaults(&scratch);
    codec_t io={f,1,2166136261u};
    int ok=transfer(&io,&scratch) && fgetc(f)==EOF;
    int error=ferror(f);
    if (fclose(f) || error) return -1;
    return ok ? 1 : 2;
}

int controller_read(controller_prefs_t *p)
{
    int primary=read_file(FILE_NAME);
    if (primary==1) { *p=scratch; return 1; }
    int backup=read_file(BACKUP);
    if (backup==1) { *p=scratch; return 2; }
    controller_defaults(p);
    return primary || backup ? -1 : 0;
}

static int matches(const char *path,const controller_prefs_t *p)
{
    return read_file(path)==1 && !memcmp(&scratch,p,sizeof(scratch));
}

int controller_write(controller_prefs_t *p)
{
#ifndef PAD_HOST_TEST
    mkdir(STORAGE_ROOT "genplusgx",0777);
    mkdir(STORAGE_ROOT "genplusgx/config",0777);
    mkdir(DIR,0777);
#endif
    FILE *f=fopen(TEMP_FILE,"wb");
    if (!f) return 0;
    codec_t io={f,0,2166136261u};
    int ok=transfer(&io,p);
    if (fclose(f) || !ok || !matches(TEMP_FILE,p)) goto fail;
    int old=read_file(FILE_NAME);
    if (old<0) goto fail;
    if (old==1) {
        if (remove(BACKUP) && errno!=ENOENT) goto fail;
        if (rename(FILE_NAME,BACKUP)) goto fail;
    } else if (old==2 && remove(FILE_NAME)) goto fail;
    /* Wii U rename needs an absent destination. Keep a good backup on recovery. */
    if (!rename(TEMP_FILE,FILE_NAME)) {
        if (matches(FILE_NAME,p)) return 1;
        if (remove(FILE_NAME)) goto fail;
    }
    if (old==1) rename(BACKUP,FILE_NAME);
fail:
    remove(TEMP_FILE);
    return 0;
}
