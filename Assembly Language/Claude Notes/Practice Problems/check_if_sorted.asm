.model small
.stack 100h
.data
    arr DW 10, 11, 50, 52, 54, 57
    n DW 6
    flag DW 1
.code
main proc
    
    mov ax, @data
    mov ds, ax
    
    mov cx, 1

check:
    cmp cx, n
    jge done
    
    mov si, cx
    dec si
    shl si, 1
    
    mov di, cx
    shl di, 1
    
    mov ax, [arr + si]
    mov bx, [arr + di]
    
    cmp ax, bx
    jle okay
    
    mov flag, 0
    jmp done
okay:
    inc cx
    jmp check
done:
    cmp flag, 1
    jne print_no     
    
    mov ah, 2
    mov dl, 'y'
    int 21h
    mov ah, 2
    mov dl, 'e'
    int 21h
    mov ah, 2
    mov dl, 's'
    int 21h
    
    jmp exit     
print_no:
    mov ah, 2
    mov dl, 'n'
    int 21h
    mov ah, 2
    mov dl, 'o'
    int 21h
exit:    
    mov ah, 4ch
    int 21h
main endp
end main