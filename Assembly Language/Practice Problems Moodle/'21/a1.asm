.model small
.stack 100h
.data
    CR equ 0Dh
    LF equ 0Ah
    n dw ?
    
.code 

    ;int n; cin >> n; 
    ;print(cr)
    ;print(lf)
    ;int i = 1;
    ;while (i <= n)
    ;   int j = n + 1;
    ;   j = j - i;
    ;   while (j > 0)
    ;       print('#')
    ;       j--
    ;   j = 1
    ;   while (j <= i)
    ;       print(j) 
    ;       j++
    ;   print(cr)
    ;   print(lf) 
    ;   i++
    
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
             
    mov cx, 1 ; cx ===> i
outer:
    cmp cx, n
    jg skip_outer
    
    mov bx, n ; bx ===> j
    inc bx
    sub bx, cx
    
    hash:
        cmp bx, 0
        jle skip_hash
        mov ah, 2
        mov dl, '#'
        int 21h
        dec bx
        jmp hash
    skip_hash:
        mov bx, 1  
    
    digit:
        cmp bx, cx
        jg skip_digit 
        
        mov ax, bx
        add ax, '0' 
        mov dl, al
        mov ah, 2
        int 21h
        
        inc bx
        jmp digit
    skip_digit:
        mov ah, 2
        mov dl, CR
        int 21h
        mov ah, 2
        mov dl, LF
        int 21h  
    
        
        inc cx 
        jmp outer
skip_outer:
    mov ah, 4ch
    int 21h

main endp

end main