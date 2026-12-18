; Return the caller's stack pointer before CALL pushed the return address.
.code
GetStackPtr64 PROC
    lea rax, [rsp + 8]
    ret
GetStackPtr64 ENDP
END
