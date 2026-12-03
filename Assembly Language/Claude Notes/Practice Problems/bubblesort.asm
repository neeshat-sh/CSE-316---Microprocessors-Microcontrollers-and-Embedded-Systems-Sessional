.model small
.stack 100h
.data
    n DW 8
    arr DW 67, 50, 10, 48, 2, 23, 1, 9
    swapped DW ? 
.code
main proc
    
    mov ax, @data
    mov ds, ax
    
    mov cx, 0
outer:
    mov bx, n
    sub bx, 2
    
    cmp cx, bx
    jg done_outer
    
    mov swapped, 0
    
    mov ax, 0
inner:
    mov bx, n
    sub bx, 2
    sub bx, cx
    
    cmp ax, bx
    jg done_inner
    
    mov si, ax
    shl si, 1
    
    mov di, ax
    inc di
    shl di, 1
    
    mov bx, [arr + si]
    mov dx, [arr + di]
    
    cmp bx, dx
    jg swap
    
    inc ax
    jmp inner
swap:
    mov [arr + di], bx
    mov [arr + si], dx
       
    mov swapped, 1
    inc ax
    jmp inner
done_inner:
    cmp swapped, 0
    je done_outer
                                
    inc cx
    jmp outer     
done_outer:   
    mov cx, 0 
    
print:
    cmp cx, n
    jge done_print
    
    mov si, cx
    shl si, 1
    
    mov ax, [arr + si]
    mov dl, 10
    
    div dl
    ; ah->units al->tens
    
    mov bx, ax
    ; bh->units bl->tens
    
    mov ah, 2
    mov dl, bl
    add dl, '0'
    int 21h
    
    mov ah, 2
    mov dl, bh
    add dl, '0'
    int 21h   
    
    mov ah, 2
    mov dl, ' '
    int 21h 
    
    inc cx
    jmp print
done_print:
    mov ah, 4ch
    int 21h
main endp
end main