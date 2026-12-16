.code

public spread_entry
public spread_entry_end

spread_entry:
    push rax
    push rcx
    mov rax, 1111111111111111h
    mov byte ptr [rax+2], 0
    mov rcx, qword ptr [rax+10h]
    cmp rcx, r8
    jne skip
    cmp byte ptr [rax+1], 0
    je spread_off
    mov byte ptr [rax+2], 1
spread_off:
    cmp byte ptr [rax], 0
    je skip
    test r9, r9
    jz skip
    mov ecx, dword ptr [rax+4]
    mov dword ptr [r9], ecx
    mov ecx, dword ptr [rax+8]
    mov dword ptr [r9+4], ecx
    mov ecx, dword ptr [rax+0Ch]
    mov dword ptr [r9+8], ecx
skip:
    pop rcx
    pop rax
    mov rax, rsp
    mov qword ptr [rax+10h], rbx
    mov qword ptr [rax+18h], rsi
    push rbp
    push r12
    jmp qword ptr [cont]
cont dq 2222222222222222h

spread_entry_end:

end
