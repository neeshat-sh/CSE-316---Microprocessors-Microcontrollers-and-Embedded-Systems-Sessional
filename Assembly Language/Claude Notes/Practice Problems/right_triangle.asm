.model small
.stack 100h
.data
    CR equ 0Dh
    LF equ 0Ah
    n DW ?
.code
main proc
    mov ax, @data
    mov ds, ax
    
    mov ah, 1
    int 21h
    and ax, 000Fh
    mov n, ax 
    
    mov ah, 2
    mov dl, CR
    int 21h
    
    mov ah, 2
    mov dl, LF
    int 21h
    
    ;i = 1
    ;while (i <= n)
    ;   j = 1
    ;   while (j <= i)
    ;       print(*)
    ;       j++
    ;   print(CR); print(LF)
    ;   i++
    ;exit
    
    mov cx, 1
outer:
    cmp cx, n
    jg done_outer
    
    mov bx, 1
inner:
    cmp bx, cx
    jg done_inner
    
    mov ah, 2
    mov dl, '*'
    int 21h
    
    inc bx
    jmp inner 
done_inner:
    mov ah, 2
    mov dl, CR
    int 21h
    
    mov ah, 2
    mov dl, LF
    int 21h
    
    inc cx   
    jmp outer
done_outer:
    mov ah, 4ch
    int 21h 
    
main endp
end main