.code

public spread_mul
public spread_mul_end

spread_mul:
    push rax
    mov rax, 1111111111111111h
    cmp byte ptr [rax+2], 0
    je real_mul
    mulss xmm0, dword ptr [rax+18h]
    pop rax
    ret
real_mul:
    pop rax
    mulss xmm0, dword ptr [rbp+57h]
    ret

spread_mul_end:

end
