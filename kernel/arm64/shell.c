#include "uart.h"
#include "lib.h"
#include "vfs.h"
#include "block.h"
#include "vancfs.h"
#include "sched.h"
#include "timer.h"

void cmd_mmio(void);
void cmd_irq(void);
void cmd_timer(void);

void cmd_heap(void);
void cmd_mmu(void);
void cmd_cpuinfo(void);
void cmd_uptime(void);
void cmd_poweroff(void);
void cmd_reboot(void);
void cmd_ls(const char *path);
void cmd_cat(const char *path);
void cmd_write_cmd(const char *args);
void cmd_append_cmd(const char *args);
void cmd_mkdir(const char *path);
void cmd_touch(const char *path);
void cmd_rm(const char *path);
void cmd_cd(const char *path);
void cmd_pwd(void);
void cmd_stat(const char *path);
void cmd_fssave(void);
void cmd_fsload(void);
void cmd_ps(void);
void cmd_spawn_demo(void);
void cmd_sleep(const char *arg);
void cmd_spawn_user(void);
void sched_yield(void);
void cmd_pmm(void);
void cmd_wm(const char *args);
void cmd_windows(void);
void wm_init(void);
void cmd_dmesg(void);
void cmd_rtc(void);
void cmd_date(void);
void cmd_virtio(void);
void cmd_mem(const char *args);
void cmd_hexdump(const char *args);
void cmd_execelf(const char *path);
void cmd_vdinfo(void);
void cmd_vddemo(void);
void cmd_memtest(void);
void cmd_mmutest(void);
void cmd_mmaptest(void);
void cmd_elftest(void);
void cmd_fdt(void);
void cmd_asidtest(void);
int virtio_rng_recover(void);
int smp_tlb_shootdown_all(void);
void cmd_blkread(const char *args);
void cmd_rng(void);
void cmd_netinfo(void);
void cmd_netrx(void);
void cmd_netsend(const char *args);
void cmd_input(void);
void cmd_smpstart(void);
void cmd_smpinfo(void);
void cmd_syscall_test(void);
void cmd_gpuinfo(void);
void cmd_gputest(void);
void cmd_fbclear(void);
void cmd_fbtext(const char *args);
void gui_run(void);
void cmd_mounts(void);
void cmd_vancfs_stress(int n);

static void cmd_help(void)
{
    kprintf("Commands:\n");
    kprintf("  help         - show this help\n");
    kprintf("  ver          - version info\n");
    kprintf("  uname        - kernel/arch info\n");
    kprintf("  cpuinfo      - CPU/system registers\n");
    kprintf("  smpinfo      - online CPUs / scheduler scope\n");
    kprintf("  smpstart     - wake CPU1..3 via PSCI CPU_ON\n");
    kprintf("  uptime       - uptime from timer ticks\n");
    kprintf("  echo ...     - print text\n");
    kprintf("  clear        - clear screen\n");
    kprintf("  history      - command history\n");
    kprintf("  ls [path]    - list directory (VFS)\n");
    kprintf("  cat <path>   - print file\n");
    kprintf("  write p txt  - write file (overwrite)\n");
    kprintf("  append p txt - append line to file\n");
    kprintf("  mkdir <path> - create directory\n");
    kprintf("  touch <path> - create empty file\n");
    kprintf("  rm <path>    - remove empty dir/file\n");
    kprintf("  cd [path]    - change directory\n");
    kprintf("  pwd          - print working directory\n");
    kprintf("  stat <path>  - file info\n");
    kprintf("  mount        - list VFS mounts\n");
    kprintf("  mkfs.vancfs  - format first block device as VancFS v2\n");
    kprintf("  vancfs.mount - mount VancFS on /mnt (replay+fsck)\n");
    kprintf("  fsck.vancfs  - replay journal + fsck check/repair\n");
    kprintf("  fssave       - snapshot VFS to virtio-blk sector 1 (legacy)\n");
    kprintf("  fsload       - restore VFS snapshot from virtio-blk (legacy)\n");
    kprintf("  ps           - task list (preemptive scheduler)\n");
    kprintf("  spawn        - spawn EL1 demo task\n");
    kprintf("  spawnuser    - spawn EL0 user task (SVC test)\n");
    kprintf("  sleep <ms>   - sleep current task\n");
    kprintf("  yield        - yield via SVC\n");
    kprintf("  wm ...       - window manager (new/list/draw/focus/write/close)\n");
    kprintf("  windows      - list windows\n");
    kprintf("  dmesg        - kernel log\n");
    kprintf("  rtc          - PL031 RTC registers\n");
    kprintf("  date         - UTC date from PL031\n");
    kprintf("  virtio       - scan virtio-mmio devices\n");
    kprintf("  blkread <s>  - read sector from virtio-blk\n");
    kprintf("  rng          - read 32 bytes from virtio-rng\n");
    kprintf("  rngreset     - reset/recover the virtio-rng queue\n");
    kprintf("  netinfo      - virtio-net config\n");
    kprintf("  netrx        - poll one raw Ethernet frame\n");
    kprintf("  netsend <txt>- transmit raw frame payload\n");
    kprintf("  input        - poll one virtio-input event\n");
    kprintf("  mem a [n]    - dump memory\n");
    kprintf("  hexdump a n  - dump memory\n");
    kprintf("  memtest      - simple RAM test\n");
    kprintf("  mmutest      - ASID isolation test\n");
    kprintf("  mmaptest     - brk/mmap/munmap reclaim test\n");
    kprintf("  elftest      - failed ELF load rollback test\n");
    kprintf("  fdt          - boot DTB / memory map\n");
    kprintf("  asidtest     - ASID generation rollover test\n");
    kprintf("  tlbshoot     - SGI TLB shootdown ack test\n");
    kprintf("  syscall      - syscall handler test (EL1 scaffold)\n");
    kprintf("  gpuinfo      - virtio-gpu/framebuffer info\n");
    kprintf("  gputest      - draw test pattern to software fb\n");
    kprintf("  fbclear      - clear software framebuffer\n");
    kprintf("  fbtext <txt> - draw text on framebuffer\n");
    kprintf("  gui          - framebuffer input event loop (ESC exits)\n");
    kprintf("  vdinfo       - VancDisplay status (EXPERIMENTAL)\n");
    kprintf("  vddemo       - VancDisplay demo (EXPERIMENTAL)\n");
    kprintf("  vdmove id x y- move surface (EXPERIMENTAL)\n");
    kprintf("  vdclose id   - close surface (EXPERIMENTAL)\n");
    kprintf("  vdfocus id   - raise/focus surface (EXPERIMENTAL)\n");
    kprintf("  execelf p    - load static ELF64 from RAMFS (EXPERIMENTAL)\n");
    kprintf("  ticks        - timer counter/frequency\n");
    kprintf("  meminfo      - basic memory info\n");
    kprintf("  mmio         - show key MMIO addresses\n");
    kprintf("  irq          - show IRQ controller status\n");
    kprintf("  timer        - timer status\n");
    kprintf("  heap         - kernel heap status\n");
    kprintf("  pmm          - physical page allocator status\n");
    kprintf("  mmu          - MMU/SCTLR/TTBR0/ASID/user-page status\n");
    kprintf("  reboot       - PSCI system reset\n");
    kprintf("  poweroff     - PSCI system off\n");
    kprintf("  panic        - trigger exception test\n");
    kprintf("  halt         - stop CPU (WFE loop)\n");
}

extern char __bss_start[], __bss_end[], __stack_top[], __end[];

#define HIST_MAX 16
#define HIST_LEN 128
static char history_buf[HIST_MAX][HIST_LEN];
static int hist_count=0;
static void hist_add(const char *line){
    if(!line||!*line) return;
    if(hist_count<HIST_MAX){ int i=0; while(line[i]&&i<HIST_LEN-1){history_buf[hist_count][i]=line[i];i++;} history_buf[hist_count][i]=0; hist_count++; }
    else { for(int i=1;i<HIST_MAX;i++){ int j=0; while(history_buf[i][j]&&j<HIST_LEN-1){history_buf[i-1][j]=history_buf[i][j];j++;} history_buf[i-1][j]=0; }
           int i=0; while(line[i]&&i<HIST_LEN-1){history_buf[HIST_MAX-1][i]=line[i];i++;} history_buf[HIST_MAX-1][i]=0; }
}
static void cmd_history(void){ for(int i=0;i<hist_count;i++) kprintf("  %d  %s\n", i+1, history_buf[i]); }

static void cmd_meminfo(void)
{
    kprintf("Memory (linker symbols):\n");
    kprintf("  bss_start: %lx\n", (unsigned long)__bss_start);
    kprintf("  bss_end:   %lx\n", (unsigned long)__bss_end);
    kprintf("  end:       %lx\n", (unsigned long)__end);
    kprintf("  stack_top: %lx\n", (unsigned long)__stack_top);
}

static void cmd_ticks(void)
{
    unsigned long f,p;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f));
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(p));
    kprintf("cntfrq: %lu (%lx)\n", f, f);
    kprintf("cntpct: %lu (%lx)\n", p, p);
}

static volatile int vfs_stress_done;
static volatile int vfs_stress_fail;
static volatile int vfs_stress_ops;
static volatile int vfs_stress_f_create, vfs_stress_f_write, vfs_stress_f_readopen;
static volatile int vfs_stress_f_readval, vfs_stress_f_unlink;

static void vfs_stress_worker(void *arg)
{
    unsigned long id = (unsigned long)arg;
    char dir[48];
    char path[64];
    char msg[8];
    char idc = (char)('0' + (id % 10));
    /* per-worker directory: /mnt/_d<id> */
    const char *dpre = "/mnt/_d";
    int dp=0; for(int i=0;dpre[i];i++) dir[dp++]=dpre[i];
    dir[dp++]=idc; dir[dp]=0;
    vfs_mkdir(dir);
    for(int iter=0; iter<12; iter++) {
        file_t f;
        int p=0; for(int i=0;dir[i];i++) path[p++]=dir[i];
        path[p++]='/'; path[p++]='f';
        path[p++]=(char)('0'+(iter%10)); path[p]=0;
        msg[0]='o'; msg[1]='k'; msg[2]=idc; msg[3]=(char)('0'+(iter%10)); msg[4]=0;
        if(vfs_open(path, VFS_O_WRITE|VFS_O_CREAT|VFS_O_TRUNC, &f)==0) {
            if(vfs_write(&f, msg, 4) != 4) { __sync_fetch_and_add(&vfs_stress_fail,1); __sync_fetch_and_add(&vfs_stress_f_write,1); }
            vfs_close(&f);
            __sync_fetch_and_add(&vfs_stress_ops,1);
        } else { __sync_fetch_and_add(&vfs_stress_fail,1); __sync_fetch_and_add(&vfs_stress_f_create,1); }
        if(vfs_open(path, VFS_O_READ, &f)==0) {
            char buf[8]; int r=vfs_read(&f, buf, sizeof(buf));
            if(r != 4 || buf[0]!='o' || buf[1]!='k' || buf[2]!=idc || buf[3]!=(char)('0'+(iter%10))) {
                vfs_type_t dt; size_t dsz=0; vfs_stat(path, &dt, &dsz);
                kprintf("vancfs.stress: read mismatch id=%lu iter=%d r=%d size=%lu\n",
                        id, iter, r, (unsigned long)dsz);
                __sync_fetch_and_add(&vfs_stress_fail,1); __sync_fetch_and_add(&vfs_stress_f_readval,1);
            }
            vfs_close(&f);
            __sync_fetch_and_add(&vfs_stress_ops,1);
        } else { __sync_fetch_and_add(&vfs_stress_fail,1); __sync_fetch_and_add(&vfs_stress_f_readopen,1); }
        if(vfs_unlink(path) != 0) { __sync_fetch_and_add(&vfs_stress_fail,1); __sync_fetch_and_add(&vfs_stress_f_unlink,1); }
        sched_yield();
    }
    vfs_unlink(dir);
    __sync_fetch_and_add(&vfs_stress_done, 1);
}

void cmd_vancfs_stress(int n)
{
    if(n < 1) n = 1;
    if(n > 4) n = 4;
    vfs_type_t t; size_t sz;
    if(vfs_stat("/mnt", &t, &sz) != 0 || t != VFS_DIR) { kprintf("vancfs.stress: /mnt not mounted\n"); return; }
    vfs_stress_done = 0; vfs_stress_fail = 0; vfs_stress_ops = 0;
    vfs_stress_f_create = vfs_stress_f_write = vfs_stress_f_readopen = 0;
    vfs_stress_f_readval = vfs_stress_f_unlink = 0;
    kprintf("vancfs.stress: spawning %d workers...\n", n);
    for(int i=0;i<n;i++) {
        char name[16]; name[0]='f'; name[1]='s'; name[2]=(char)('0'+i); name[3]=0;
        sched_spawn_kernel(name, vfs_stress_worker, (void*)(unsigned long)i);
    }
    /* Wait for the workers. Synchronous virtio block I/O behind one global
     * VancFS lock is slow under four CPUs, so the timeout is deliberately
     * generous; it is a hang detector, not a performance benchmark. */
    unsigned long start = timer_ticks();
    int timed_out = 0;
    while(vfs_stress_done < n) {
        sched_yield();
        for(volatile int z=0; z<50000; z++) {}
        if((timer_ticks() - start) > 6000) { timed_out = 1; break; } /* ~60s */
    }
    kprintf("vancfs.stress: done=%d/%d ops=%d fail=%d (create=%d write=%d readopen=%d readval=%d unlink=%d)\n",
            vfs_stress_done, n, vfs_stress_ops, vfs_stress_fail,
            vfs_stress_f_create, vfs_stress_f_write, vfs_stress_f_readopen,
            vfs_stress_f_readval, vfs_stress_f_unlink);
    if(timed_out) {
        /* Never run fsck while workers may still touch the filesystem. */
        kprintf("vancfs.stress: timeout waiting for workers\n");
        cmd_ps();
        kprintf("vancfs.stress: FAIL\n");
        return;
    }
    extern int vancfs_fsck_cmd(void);
    int fr = vancfs_fsck_cmd();
    kprintf("vancfs.stress: fsck=%s (%d)\n", fr==0?"CLEAN":(fr>0?"REPAIRED":"ERROR"), fr);
    kprintf(vfs_stress_fail==0 && vfs_stress_done==n && fr==0 ? "vancfs.stress: PASS\n" : "vancfs.stress: FAIL\n");
}

static void run_cmd(char *line)
{
    while(*line==' ') line++;
    if(*line==0) return;
    hist_add(line);
    if(kstrcmp(line,"help")==0) { cmd_help(); return; }
    if(kstrcmp(line,"ver")==0) { kprintf("VancOs ARM64 kernel 0.10-arm64-dev\n"); return; }
    if(kstrcmp(line,"uname")==0) { kprintf("VancOs arm64 aarch64 qemu-virt\n"); return; }
    if(kstrcmp(line,"cpuinfo")==0) { cmd_cpuinfo(); return; }
    if(kstrcmp(line,"smpinfo")==0) { cmd_smpinfo(); return; }
    if(kstrcmp(line,"smpstart")==0) { cmd_smpstart(); return; }
    if(kstrcmp(line,"uptime")==0) { cmd_uptime(); return; }
    if(kstrcmp(line,"clear")==0) { uart_puts("\033[2J\033[H"); return; }
    if(kstrcmp(line,"history")==0) { cmd_history(); return; }
    if(kstrcmp(line,"pwd")==0) { cmd_pwd(); return; }
    if(kstrcmp(line,"ls")==0) { cmd_ls(""); return; }
    if(kstarts(line,"ls ")) { cmd_ls(line+3); return; }
    if(kstarts(line,"cat ")) { cmd_cat(line+4); return; }
    if(kstarts(line,"write ")) { cmd_write_cmd(line+6); return; }
    if(kstarts(line,"append ")) { cmd_append_cmd(line+7); return; }
    if(kstarts(line,"mkdir ")) { cmd_mkdir(line+6); return; }
    if(kstarts(line,"touch ")) { cmd_touch(line+6); return; }
    if(kstarts(line,"rm ")) { cmd_rm(line+3); return; }
    if(kstrcmp(line,"cd")==0) { cmd_cd("/"); return; }
    if(kstarts(line,"cd ")) { cmd_cd(line+3); return; }
    if(kstarts(line,"stat ")) { cmd_stat(line+5); return; }
    if(kstrcmp(line,"mount")==0) { cmd_mounts(); return; }
    if(kstrcmp(line,"mkfs.vancfs")==0) {
        extern int vancfs_format(block_dev_t *dev);
        block_dev_t *bd = block_first();
        if(!bd){ kprintf("mkfs.vancfs: no block device\n"); return; }
        int r = vancfs_format(bd);
        if(r==0) kprintf("mkfs.vancfs: formatted %s\n", bd->name);
        else kprintf("mkfs.vancfs: failed %d\n", r);
        return;
    }
    if(kstrcmp(line,"vancfs.mount")==0) {
        extern const vfs_fs_ops_t vancfs_fs_ops;
        extern int vancfs_probe(block_dev_t *dev);
        block_dev_t *bd = block_first();
        if(!bd){ kprintf("vancfs.mount: no block device\n"); return; }
        if(vancfs_probe(bd)!=0){ kprintf("vancfs.mount: no vancfs on %s (run mkfs.vancfs)\n", bd->name); return; }
        int r = vfs_mount("/mnt", &vancfs_fs_ops, bd->name);
        kprintf(r==0?"vancfs: mounted /mnt\n":"vancfs: mount failed %d\n", r);
        return;
    }
    if(kstrcmp(line,"fsck.vancfs")==0 || kstrcmp(line,"fsck")==0) { cmd_fsck(); return; }
    if(kstrcmp(line,"vancfs.debug_dirty")==0) { cmd_vancfs_debug_dirty(); return; }
    if(kstrcmp(line,"vancfs.debug_corrupt")==0) { cmd_vancfs_debug_corrupt(); return; }
    if(kstrcmp(line,"vancfs.debug_badsb")==0) { cmd_vancfs_debug_badsb(); return; }
    if(kstrcmp(line,"vancfs.debug_failcommit")==0) { cmd_vancfs_debug_failcommit(); return; }
    if(kstrcmp(line,"vancfs.stress")==0) { cmd_vancfs_stress(1); return; }
    if(kstarts(line,"vancfs.stress ")) { int n=1; const char *a=line+14; while(*a==' ')a++; while(*a>='0'&&*a<='9'){ n=n*10+(*a-'0'); a++; } cmd_vancfs_stress(n); return; }
    if(kstrcmp(line,"fssave")==0) { cmd_fssave(); return; }
    if(kstrcmp(line,"fsload")==0) { cmd_fsload(); return; }
    if(kstrcmp(line,"ps")==0) { cmd_ps(); return; }
    if(kstrcmp(line,"spawn")==0) { cmd_spawn_demo(); return; }
    if(kstrcmp(line,"spawnuser")==0) { cmd_spawn_user(); return; }
    if(kstarts(line,"sleep ")) { cmd_sleep(line+6); return; }
    if(kstrcmp(line,"sleep")==0) { cmd_sleep("1000"); return; }
    if(kstrcmp(line,"yield")==0) { sched_yield(); return; }
    if(kstrcmp(line,"wm")==0) { cmd_wm(""); return; }
    if(kstarts(line,"wm ")) { cmd_wm(line+3); return; }
    if(kstrcmp(line,"windows")==0) { cmd_windows(); return; }
    if(kstrcmp(line,"dmesg")==0) { cmd_dmesg(); return; }
    if(kstrcmp(line,"rtc")==0) { cmd_rtc(); return; }
    if(kstrcmp(line,"date")==0) { cmd_date(); return; }
    if(kstrcmp(line,"virtio")==0) { cmd_virtio(); return; }
    if(kstarts(line,"blkread ")) { cmd_blkread(line+8); return; }
    if(kstrcmp(line,"rng")==0) { cmd_rng(); return; }
    if(kstrcmp(line,"rngreset")==0) {
        int r = virtio_rng_recover();
        kprintf("rngreset: %s (%d)\n", r==0?"PASS":"FAIL", r);
        if(r==0) cmd_rng();
        return;
    }
    if(kstrcmp(line,"netinfo")==0) { cmd_netinfo(); return; }
    if(kstrcmp(line,"netrx")==0) { cmd_netrx(); return; }
    if(kstarts(line,"netsend ")) { cmd_netsend(line+8); return; }
    if(kstrcmp(line,"input")==0) { cmd_input(); return; }
    if(kstarts(line,"mem ")) { cmd_mem(line+4); return; }
    if(kstarts(line,"hexdump ")) { cmd_hexdump(line+8); return; }
    if(kstrcmp(line,"memtest")==0) { cmd_memtest(); return; }
    if(kstrcmp(line,"mmutest")==0) { cmd_mmutest(); return; }
    if(kstrcmp(line,"mmaptest")==0) { cmd_mmaptest(); return; }
    if(kstrcmp(line,"elftest")==0) { cmd_elftest(); return; }
    if(kstrcmp(line,"fdt")==0) { cmd_fdt(); return; }
    if(kstrcmp(line,"asidtest")==0) { cmd_asidtest(); return; }
    if(kstrcmp(line,"tlbshoot")==0) { int a=smp_tlb_shootdown_all(); kprintf("tlbshoot: %s (%d acks)\n", a<0?"FAIL":"PASS", a); return; }
    if(kstrcmp(line,"syscall")==0) { cmd_syscall_test(); return; }
    if(kstrcmp(line,"gpuinfo")==0) { cmd_gpuinfo(); return; }
    if(kstrcmp(line,"gputest")==0) { cmd_gputest(); return; }
    if(kstrcmp(line,"fbclear")==0) { cmd_fbclear(); return; }
    if(kstarts(line,"fbtext ")) { cmd_fbtext(line+7); return; }
    if(kstrcmp(line,"gui")==0) { gui_run(); return; }
    if(kstrcmp(line,"ticks")==0) { cmd_ticks(); return; }
    if(kstrcmp(line,"meminfo")==0) { cmd_meminfo(); return; }
    if(kstrcmp(line,"mmio")==0) { cmd_mmio(); return; }
    if(kstrcmp(line,"irq")==0) { cmd_irq(); return; }
    if(kstrcmp(line,"timer")==0) { cmd_timer(); return; }
    if(kstrcmp(line,"heap")==0) { cmd_heap(); return; }
    if(kstrcmp(line,"pmm")==0) { cmd_pmm(); return; }
    if(kstrcmp(line,"mmu")==0) { cmd_mmu(); return; }
    if(kstrcmp(line,"reboot")==0) { cmd_reboot(); return; }
    if(kstrcmp(line,"poweroff")==0) { cmd_poweroff(); return; }
    if(kstrcmp(line,"vdinfo")==0) { cmd_vdinfo(); return; }
    if(kstrcmp(line,"vddemo")==0) { cmd_vddemo(); return; }
    if(kstarts(line,"vdmove ")) { /* vdmove id x y */ unsigned id=0; const char *p=line+7; while(*p==' ')p++; while(*p>='0'&&*p<='9'){id=id*10+(*p-'0');p++;} while(*p==' ')p++; int sx=0,sy=0,neg=0; if(*p=='-'){neg=1;p++;} while(*p>='0'&&*p<='9'){sx=sx*10+(*p-'0');p++;} if(neg)sx=-sx; while(*p==' ')p++; neg=0; if(*p=='-'){neg=1;p++;} while(*p>='0'&&*p<='9'){sy=sy*10+(*p-'0');p++;} if(neg)sy=-sy; extern int vd_surface_move(unsigned int,int,int); kprintf(vd_surface_move(id,sx,sy)==0?"vd: moved\n":"vd: not found\n"); return; }
    if(kstarts(line,"vdclose ")) { unsigned id=0; const char *p=line+8; while(*p>='0'&&*p<='9'){id=id*10+(*p-'0');p++;} extern int vd_surface_destroy(unsigned int); kprintf(vd_surface_destroy(id)==0?"vd: closed\n":"vd: not found\n"); return; }
    if(kstarts(line,"vdfocus ")) { unsigned id=0; const char *p=line+8; while(*p>='0'&&*p<='9'){id=id*10+(*p-'0');p++;} extern int vd_surface_raise(unsigned int); kprintf(vd_surface_raise(id)==0?"vd: focused\n":"vd: not found\n"); return; }
    if(kstarts(line,"execelf ")) { cmd_execelf(line+8); return; }
    if(kstrcmp(line,"halt")==0) { kprintf("Halting.\n"); for(;;) __asm__ volatile("wfe"); }
    if(kstrcmp(line,"panic")==0) { kprintf("Triggering exception...\n"); __asm__ volatile("brk #1"); return; }
    if(kstarts(line,"echo ")) { kprintf("%s\n", line+5); return; }
    kprintf("unknown command: %s (try help)\n", line);
}

void shell_run(void)
{
    char line[160];
    unsigned int n=0;
    kprintf("vancos-arm64# ");
    for(;;){
        uart_flush();
        /* Timer preemption is IRQ-driven (PPI30). */
        char c = uart_getc();
        if(c=='\r'||c=='\n'){ uart_puts("\n"); line[n]=0; run_cmd(line); n=0; kprintf("vancos-arm64# "); }
        else if(c==0x7f||c==0x08){ if(n>0){ n--; uart_puts("\b \b"); } }
        else if(c>=32 && c<127 && n<sizeof(line)-1){ line[n++]=c; uart_putc(c); }
    }
}
