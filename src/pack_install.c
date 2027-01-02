/* Optional graphics packs. The downloaded data is never executed or unpacked
 * as a directory. Only the exact approved output can reach the game.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "pack_install.h"
#include "mac_asset_import.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#else
#include <unistd.h>
#include <spawn.h>
#include <sys/wait.h>
#include <signal.h>
#include <poll.h>
#include <errno.h>
#ifdef __APPLE__
#include <CommonCrypto/CommonDigest.h>
#include <crt_externs.h>
#define environ (*_NSGetEnviron())
#else
#include <openssl/sha.h>
extern char **environ;
#endif
#endif

#include "pack_downloads.inc"
#define PACK_HOST "https://prince-remastered-packs.pages.dev/"

/* The v1.1.1 and v1.1.2/v1.1.3 DOS-based Sands add-ons share a size.
 * Accept only the exact published patch and its matching output pair. */
static const char previous_sands_sha[] = "23813cbba19a7ea10173512e297fffed9125882de170e84623d619e4f54a9add";

static const PackDownload standing_sands = {
    "sands_time", "sands-time.ppr", "7f5281fbb20c/sands-time.ppr", 6791970, 6772770,
    "7f5281fbb20c28c7b32034b0b16353d3b9fdd5f6cdfcc3529e79e96b371ea161",
    "239ea6ee6b35f15d0edc3a8508db76ba9adee13dbfd735860d3a21527d9c913e"
};

/* Keep offline installs of the published v1.1.4 animation pack working. */
static const PackDownload motion_sands = {
    "sands_time", "sands-time.ppr", "76a22ea0fedf/sands-time.ppr", 6784419, 6765219,
    "76a22ea0fedf055b7a926796f29dcac72e10d0b07fcdc92024287f1ae9053703",
    "f156cb39bfc74cf20b9450d4845da6a0516d913c81957cfb000b2245a15b9c9a"
};

/* Earlier development builds used a local Mac-based Sands patch. */
static const PackDownload legacy_sands = {
    "sands_time", "sands-time.ppr", NULL, 5892863, 6772770,
    "f3ef925826a00e73ed4db3637599e9ff81a002c40fb068e47de430b964ff0ff7",
    "2d05d6930c342c0f0470b5e745293bc49391a0593d67b5407dd19b29a10873e9"
};
static const char mac_sha[] = "3a386ced64ccb7c21b68873d30dbcd08fcabf54f2415f8a3b992fafb41d11ff0";

static int matches(const Uint8 *buf, size_t size, const char *expected) {
    Uint8 hash[32];
#ifdef _WIN32
    BCRYPT_ALG_HANDLE algo;
    if (BCryptOpenAlgorithmProvider(&algo, BCRYPT_SHA256_ALGORITHM, NULL, 0)) return 0;
    BCRYPT_HASH_HANDLE ctx=NULL;
    NTSTATUS result=BCryptCreateHash(algo,&ctx,NULL,0,NULL,0,0);
    if (!result) result=BCryptHashData(ctx,(PUCHAR)buf,(ULONG)size,0);
    if (!result) result=BCryptFinishHash(ctx,hash,sizeof(hash),0);
    if (ctx) BCryptDestroyHash(ctx);
    BCryptCloseAlgorithmProvider(algo, 0);
    if (result) return 0;
#elif defined(__APPLE__)
    if (!CC_SHA256(buf, (CC_LONG)size, hash)) return 0;
#else
    if (!SHA256(buf, size, hash)) return 0;
#endif
    const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < sizeof(hash); i++)
        if (hex[hash[i] >> 4] != expected[2*i] || hex[hash[i] & 15] != expected[2*i+1]) return 0;
    return 1;
}

static Uint32 number(const Uint8 *p) {
    Uint32 n;
    memcpy(&n, p, sizeof(n));
    return SDL_SwapLE32(n);
}

/* Existing custom/editor packs may differ from the download. Validate the
 * table before offering Play, without requiring the official digest. */
int pack_file_status(const char *path) {
    SDL_RWops *f = SDL_RWFromFile(path, "rb");
    if (!f) return 0;
    Sint64 size = SDL_RWsize(f);
    Uint8 header[16], entry[36];
    int ok = size >= 16 && size <= 64*1024*1024 && SDL_RWread(f, header, 16, 1) == 1 &&
             !memcmp(header, "POPSPAK1", 8) && number(header+8)==1;
    Uint32 count = ok ? number(header+12) : 0;
    ok = count && count <= 10000 && 16+36*count <= size;
    for (Uint32 i=0; ok && i<count; i++) {
        ok = SDL_RWread(f, entry, 36, 1)==1 && memchr(entry,0,16) && memchr(entry+16,0,4) &&
             number(entry+28)>=16+36*count && (Uint64)number(entry+28)+number(entry+32)<=(Uint64)size;
    }
    SDL_RWclose(f);
    return ok ? 1 : -1;
}

static int read_exact(const char *path, Uint8 *buf, size_t size) {
    SDL_RWops *f = SDL_RWFromFile(path, "rb");
    if (!f) return 0;
    int ok = SDL_RWsize(f)==(Sint64)size && SDL_RWread(f,buf,1,size)==size;
    SDL_RWclose(f);
    return ok;
}

const PackDownload *pack_catalog_entry(const char *id) {
    for (size_t i=0; i<SDL_arraysize(downloads); i++)
        if (!strcmp(downloads[i].id,id)) return &downloads[i];
    return NULL;
}

/* Resolve once per selection. Local files take priority over the public URL. */
void pack_source(PackInstall *job, const char *directory, const char *id) {
    SDL_free(job->local);
    job->local = NULL;
    job->url[0] = 0;
    job->previous_sha = NULL;
    job->download = pack_catalog_entry(id);
    const PackDownload *pack=job->download;
    if (!pack) return;
    int sands=!strcmp(id,"sands_time");
    char *path = NULL;
    if (SDL_asprintf(&path,"%s%s",directory,pack->filename)<0) return;
    SDL_RWops *f=SDL_RWFromFile(path,"rb");
    if (f) {
        if (sands) {
            Sint64 size=SDL_RWsize(f);
            if (size==(Sint64)legacy_sands.size) job->download=&legacy_sands;
            else if (size==(Sint64)standing_sands.size) job->download=&standing_sands;
            else if (size==(Sint64)motion_sands.size) job->download=&motion_sands;
        }
        SDL_RWclose(f);
        job->local=path;
        return;
    }
    SDL_free(path);
    SDL_snprintf(job->url,sizeof(job->url),"%s%s",PACK_HOST,pack->path);
    if (!sands || SDL_asprintf(&path,"%sdata/sands-source.cfg",directory)<0) return;
    f=SDL_RWFromFile(path,"rb");
    SDL_free(path);
    if (!f) return;
    job->download=&legacy_sands;
    Sint64 len = SDL_RWsize(f);
    if (len>8 && len<(Sint64)sizeof(job->url) && SDL_RWread(f,job->url,1,(size_t)len)==(size_t)len) {
        job->url[len]=0;
        while (len && (job->url[len-1]=='\r' || job->url[len-1]=='\n')) job->url[--len]=0;
        if (strncmp(job->url,"https://",8) || len<=8 || strchr(job->url,'@')) job->url[0]=0;
        for (int i=0; i<len; i++)
            if ((unsigned char)job->url[i]<=32 || (unsigned char)job->url[i]>=127) job->url[0]=0;
    } else job->url[0]=0;
    SDL_RWclose(f);
}

#ifdef _WIN32
static wchar_t *as_wide(const char *s) {
    return (wchar_t*)SDL_iconv_string("UTF-16LE","UTF-8",s,strlen(s)+1);
}
#endif

/* Never overwrite a backup or an intervening installation. */
int pack_move_aside(const char *from, const char *to) {
#ifdef _WIN32
    wchar_t *src=as_wide(from), *dst=as_wide(to);
    int ok=src && dst && MoveFileW(src,dst);
    SDL_free(src); SDL_free(dst);
    return ok;
#else
    if (link(from,to)) return 0;
    if (!unlink(from)) return 1;
    unlink(to);
    return 0;
#endif
}

static int download(PackInstall *j, Uint8 *out) {
    const size_t size=j->download->size;
    size_t used=0;
    int ok=0;
#ifdef _WIN32
    wchar_t *url=as_wide(j->url), host[256], path[1024];
    URL_COMPONENTS u;
    SDL_zero(u);
    u.dwStructSize=sizeof(u);
    u.lpszHostName=host; u.dwHostNameLength=SDL_arraysize(host);
    u.lpszUrlPath=path; u.dwUrlPathLength=SDL_arraysize(path);
    HINTERNET session=NULL,connection=NULL,request=NULL;
    if (!url || !WinHttpCrackUrl(url,0,0,&u) || u.nScheme!=INTERNET_SCHEME_HTTPS) goto done;
    session=WinHttpOpen(L"PrinceRemastered",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,NULL,NULL,0);
    if (!session || !WinHttpSetTimeouts(session,5000,5000,5000,10000)) goto done;
    connection=WinHttpConnect(session,host,u.nPort,0);
    if (!connection) goto done;
    request=WinHttpOpenRequest(connection,L"GET",path,NULL,NULL,NULL,WINHTTP_FLAG_SECURE);
    DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER, status=0, len=sizeof(status);
    if (!request || !WinHttpSetOption(request,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy)) ||
        !WinHttpSendRequest(request,NULL,0,NULL,0,0,0) || !WinHttpReceiveResponse(request,NULL) ||
        !WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,NULL,&status,&len,NULL) ||
        status!=200) goto done;
    while (used<=size && !SDL_AtomicGet(&j->cancel)) {
        DWORD got=0;
        if (!WinHttpReadData(request,out+used,(DWORD)SDL_min(32768,size+1-used),&got)) break;
        if (!got) {ok=1;break;}
        used+=got;
        SDL_AtomicSet(&j->percent,(int)(used*95/size));
    }
done:
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    SDL_free(url);
#else
    /* Use the OS curl without a shell, user curlrc, URL globbing or redirects.
     * Pipe into bounded memory so cancellation never leaves a partial file. */
    int fd[2];
    if (pipe(fd)) return 0;
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions)) {close(fd[0]);close(fd[1]);return 0;}
    char *args[]={"/usr/bin/curl","-q","-fgs","--proto","=https","--connect-timeout","8",
                  "--max-time","90","--url",j->url,NULL};
    // Portable builds use the bundled HTTPS client even without curl.
    char **command=args;
#ifdef __linux__
    char *dir=SDL_GetBasePath(), *helper=NULL;
    char *fetch[]={NULL,"fetch",j->url+sizeof(PACK_HOST)-1,NULL};
    if (dir && !strncmp(j->url,PACK_HOST,sizeof(PACK_HOST)-1) &&
        SDL_asprintf(&helper,"%sruntime/prince-update",dir)>=0 && !access(helper,X_OK)) {
        fetch[0]=helper;
        command=fetch;
    }
    SDL_free(dir);
#endif
    pid_t pid;
    int failed=posix_spawn_file_actions_addclose(&actions,fd[0]) ||
               posix_spawn_file_actions_adddup2(&actions,fd[1],STDOUT_FILENO) ||
               posix_spawn_file_actions_addclose(&actions,fd[1]) ||
               posix_spawn(&pid,command[0],&actions,NULL,command,environ);
#ifdef __linux__
    SDL_free(helper);
#endif
    posix_spawn_file_actions_destroy(&actions);
    close(fd[1]);
    if (failed) {close(fd[0]);return 0;}
    struct pollfd pollfd={fd[0],POLLIN,0};
    while (used<=size && !SDL_AtomicGet(&j->cancel)) {
        int ready=poll(&pollfd,1,100);
        if (!ready || (ready<0 && errno==EINTR)) continue;
        if (ready<0) break;
        ssize_t n=read(fd[0],out+used,size+1-used);
        if (n<0 && errno==EINTR) continue;
        if (n<=0) {ok=n==0;break;}
        used+=(size_t)n;
        SDL_AtomicSet(&j->percent,(int)(used*95/size));
    }
    close(fd[0]);
    if (!ok) kill(pid,SIGTERM);
    int status;
    while (waitpid(pid,&status,0)<0) if (errno!=EINTR) return 0;
    ok=ok && WIFEXITED(status) && WEXITSTATUS(status)==0;
#endif
    return ok && used==size;
}

static int assemble(const Uint8 *base, size_t base_size, const Uint8 *patch, size_t size,
                    Uint8 *out, size_t output_size) {
    if (memcmp(patch,"PPRART01",8)) return 0;
    size_t pos=8, used=0;
    while (pos<size) {
        if (size-pos<8) return 0;
        size_t offset=number(patch+pos), n=number(patch+pos+4);
        pos+=8;
        if (!n || n>output_size-used) return 0;
        if (offset) {
            if (offset>base_size || n>base_size-offset) return 0;
            memcpy(out+used,base+offset,n);
        } else {
            if (n>size-pos) return 0;
            memcpy(out+used,patch+pos,n);
            pos+=n;
        }
        used+=n;
    }
    return used==output_size;
}

/* Recheck the exact approved predecessor immediately before committing.
 * Imported and locally edited packs never qualify by filename alone. */
static int predecessor(const char *path, const char *expected) {
    SDL_RWops *f=SDL_RWFromFile(path,"rb");
    if(!f) return 0;
    Sint64 size=SDL_RWsize(f);
    Uint8 *data=size>0 && size<=64*1024*1024 ? malloc((size_t)size) : NULL;
    int ok=data && SDL_RWread(f,data,(size_t)size,1)==1 && matches(data,(size_t)size,expected);
    SDL_RWclose(f);
    free(data);
    return ok;
}

int pack_install_worker(void *context) {
    PackInstall *j=context;
    const PackDownload *d=j->download;
    int legacy=d==&legacy_sands;
    size_t base_size=legacy?3925948:DOS_BASE_SIZE;
    Uint8 *base=malloc(base_size), *patch=malloc(d->size+1), *output=malloc(d->output_size);
    const char *error=NULL;
    if (!base || !patch || !output) error="Not enough memory.";
    else if (!read_exact(j->base,base,base_size) || !matches(base,base_size,legacy?mac_sha:DOS_BASE_SHA))
        error=legacy?"Old add-on needs Macintosh Classic.":"Check the DOS Classic graphics file.";
    else if (j->local) {
        if (!read_exact(j->local,patch,d->size)) error="Cannot read the local add-on.";
    } else {
        for (int attempt=0; attempt<3 && !SDL_AtomicGet(&j->cancel); attempt++) {
            if (attempt) {
                for (int i=0; i<10*attempt && !SDL_AtomicGet(&j->cancel); i++) SDL_Delay(100);
                if (SDL_AtomicGet(&j->cancel)) break;
                SDL_AtomicSet(&j->percent,0);
            }
            if (download(j,patch)) {error=NULL;break;}
            error="Download failed. Check your connection.";
        }
    }
    if (!error && !SDL_AtomicGet(&j->cancel)) {
        SDL_AtomicSet(&j->percent,97);
        int previous = j->local && d==&standing_sands &&
                       matches(patch,d->size,previous_sands_sha);
        if ((!previous && !matches(patch,d->size,d->sha)) ||
            !assemble(base,base_size,patch,d->size,output,d->output_size) ||
            !matches(output,d->output_size,previous ? legacy_sands.output_sha : d->output_sha)) error="Verification failed. Get a fresh copy.";
        else if (!SDL_AtomicGet(&j->cancel)) {
            if (j->previous_sha && !predecessor(j->output,j->previous_sha))
                error="Pack changed. Check for updates again.";
            else if (!launcher_save_file(j->output,output,d->output_size,j->previous_sha!=NULL))
                error="Cannot save pack. Check files and permissions.";
            else j->success=1;
        }
    }
    if (!j->success) SDL_strlcpy(j->message,SDL_AtomicGet(&j->cancel) ? "Install cancelled." :
                                error ? error : "Install failed.",sizeof(j->message));
    free(output);free(patch);free(base);
    SDL_AtomicSet(&j->done,1);
    return 0;
}
