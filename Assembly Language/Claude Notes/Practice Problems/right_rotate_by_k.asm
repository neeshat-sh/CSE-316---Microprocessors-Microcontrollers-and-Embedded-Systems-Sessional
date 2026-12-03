.model small
.stack 100h            
.data 
    CR equ 0Dh
    LF equ 0Ah
    n DW 5       
    arr DW 1,2,3,4,5
    k DW ?       
.code            
main proc
     
    mov ax, @data
    mov ds, ax
     
    mov ah, 1
    int 21h
    and ax, 000Fh
    mov k, ax  
    
    mov ah, 2
    mov dl, CR
    int 21h
    
    mov ah, 2
    mov dl, LF
    int 21h 
     
    mov cx, 1; ==> i
rotate:
    cmp cx, k
    jg done_rotating
    
    mov si, n
    dec si
    shl si, 1
    push [arr + si]
    
    mov bx, n; ==> j
    dec bx; n-1
inner:
    cmp bx, 0
    jle done_inner
    
    mov si, bx
    dec si
    shl si, 1
    
    mov di, bx
    shl di, 1
    
    push [arr + si]
    
    pop [arr + di]
    
    dec bx
    jmp inner
done_inner: 
    pop [arr + 0]
    inc cx
    jmp rotate  
done_rotating:
    mov cx, 0
print:
    mov bx, n       
    cmp cx, bx
    jge done_printing
    
    mov si, cx
    shl si, 1
    
    mov bx, [arr + si]
    mov dx, bx
    
    mov ah, 2
    add dl, '0'
    int 21h
     
    mov ah, 2
    mov dl, ' '
    int 21h
     
    inc cx
    jmp print 
done_printing:
    mov ah, 4ch
    int 21h    
main endp
end main