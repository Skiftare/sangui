/* Trusted standalone x86_64 synthetic sandbox probe. No libc / dependencies. */
.global _start
.section .text
_start:
    mov (%rsp),%rax
    lea 16(%rsp,%rax,8),%r8
    mov (%r8),%rsi
    test %rsi,%rsi
    jz bad
    cmpq $0,8(%r8)
    jne bad
    cmpl $0x474e414c,(%rsi)
    jne bad
    cmpw $0x433d,4(%rsi)
    jne bad
    cmpb $0,6(%rsi)
    jne bad
    sub $512,%rsp
    xor %eax,%eax
    xor %edi,%edi
    mov %rsp,%rsi
    mov $511,%edx
    syscall
    cmp $2,%rax
    jl bad
    cmpb $10,-1(%rsp,%rax)
    jne bad
    movb $0,-1(%rsp,%rax)
    mov %rsp,%rsi
    call inaccessible
    lea home(%rip),%rsi
    call inaccessible
    lea run(%rip),%rsi
    call inaccessible
    lea proc(%rip),%rsi
    call inaccessible
    mov $41,%eax
    mov $2,%edi
    mov $1,%esi
    xor %edx,%edx
    syscall
    cmp $-1,%rax
    jne bad
    mov $41,%eax
    mov $1,%edi
    mov $1,%esi
    xor %edx,%edx
    syscall
    cmp $-1,%rax
    jne bad
    mov $57,%eax
    syscall
    cmp $-1,%rax
    jne bad
    mov $3,%edi
fds:
    mov $72,%eax
    mov $1,%esi
    syscall
    cmp $-9,%rax
    jne bad
    inc %edi
    cmp $32,%edi
    jne fds
    mov $1,%eax
    mov $1,%edi
    lea pass(%rip),%rsi
    mov $5,%edx
    syscall
    cmp $5,%rax
    jne bad
    xor %edi,%edi
    jmp done
inaccessible:
    mov $257,%eax
    mov $-100,%edi
    xor %edx,%edx
    xor %r10d,%r10d
    syscall
    test %rax,%rax
    jns bad
    ret
bad:
    mov $1,%edi
done:
    mov $60,%eax
    syscall
.section .rodata
home: .asciz "/home"
run: .asciz "/run"
proc: .asciz "/proc/self"
pass: .ascii "PASS\n"
.section .note.GNU-stack,"",@progbits
