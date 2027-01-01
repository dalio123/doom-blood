// Minimal MSVC-ABI startup for cross-linking on Linux without the Windows SDK.
// Everything else comes from ucrtbase, which ships with Windows 10 and 11.
typedef void (*pvfv)(void);
typedef int (*pifv)(void);
int main(int, char **, char **);
int _configure_narrow_argv(int);
int _initialize_narrow_environment(void);
char **_get_initial_narrow_environment(void);
int *__p___argc(void);
char ***__p___argv(void);
void _set_app_type(int);
void _initterm(pvfv *, pvfv *);
int _initterm_e(pifv *, pifv *);
__declspec(noreturn) void exit(int);

int _fltused = 0x9875;
unsigned int _tls_index = 0;

#pragma section(".tls", long, read, write)
#pragma section(".tls$ZZZ", long, read, write)
#pragma section(".CRT$XIA", long, read)
#pragma section(".CRT$XIZ", long, read)
#pragma section(".CRT$XCA", long, read)
#pragma section(".CRT$XCZ", long, read)
#pragma section(".CRT$XLA", long, read)
#pragma section(".CRT$XLZ", long, read)
#pragma section(".rdata$T", long, read)
__declspec(allocate(".tls")) char _tls_start = 0;
__declspec(allocate(".tls$ZZZ")) char _tls_end = 0;
__declspec(allocate(".CRT$XIA")) pifv __xi_a = 0;
__declspec(allocate(".CRT$XIZ")) pifv __xi_z = 0;
__declspec(allocate(".CRT$XCA")) pvfv __xc_a = 0;
__declspec(allocate(".CRT$XCZ")) pvfv __xc_z = 0;
typedef void(__stdcall *tlscb)(void *, unsigned long, void *);
__declspec(allocate(".CRT$XLA")) tlscb __xl_a = 0;
__declspec(allocate(".CRT$XLZ")) tlscb __xl_z = 0;
struct tls_dir { void *start, *end, *index, *callbacks; unsigned zero_fill, flags; };
__declspec(allocate(".rdata$T")) extern const struct tls_dir _tls_used = {
    &_tls_start, &_tls_end, &_tls_index, &__xl_a + 1, 0, 0};

__asm__(".globl __chkstk\n__chkstk:\n"
        "  pushq %rcx\n  pushq %rax\n  cmpq $0x1000, %rax\n  leaq 24(%rsp), %rcx\n  jb 2f\n"
        "1: subq $0x1000, %rcx\n  testq %rcx, (%rcx)\n  subq $0x1000, %rax\n"
        "  cmpq $0x1000, %rax\n  ja 1b\n"
        "2: subq %rax, %rcx\n  testq %rcx, (%rcx)\n  popq %rax\n  popq %rcx\n  retq\n");

void mainCRTStartup(void) {
    _set_app_type(1);
    _configure_narrow_argv(1);
    _initialize_narrow_environment();
    if (_initterm_e(&__xi_a, &__xi_z)) exit(255);
    _initterm(&__xc_a, &__xc_z);
    exit(main(*__p___argc(), *__p___argv(), _get_initial_narrow_environment()));
}
void WinMainCRTStartup(void) { mainCRTStartup(); }
