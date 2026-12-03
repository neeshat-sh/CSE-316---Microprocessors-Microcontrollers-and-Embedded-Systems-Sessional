.model small
.stack 100h
.data
    CR equ 0Dh
    LF equ 0Ah
    
    pos DW ?
    val DW ?
    
    arr DW 0,1,2,3,5,6,7,8,9,? ; 4 missing, to be inserted at pos 4

.code
main proc
    mov ax, @data
    mov ds, ax
    
    mov ah, 1
    int 21h
    and ax, 000Fh
    mov pos, ax
    
    mov ah, 2
    mov dl, ' '
    int 21h
    
    mov ah, 1
    int 21h
    and ax, 000Fh
    mov val, ax
    
    mov ah, 2
    mov dl, CR
    int 21h
    mov ah, 2
    mov dl, LF
    int 21h
    
    mov cx, 9          ; cx = index of the last slot (9), NOT a byte offset
     
shift:
    cmp cx, pos
    jle done_shift 
       
    mov si, cx
    dec si             ; si = index cx-1
    shl si, 1          ; convert to byte offset
    mov bx, [arr + si]
    
    mov di, cx
    shl di, 1          ; convert index cx to byte offset
    mov [arr + di], bx
    
    dec cx
    jmp shift
done_shift:
    mov bx, pos
    shl bx, 1          ; index -> byte offset
    mov dx, val
    mov [arr + bx], dx  
    
    mov cx, 0
print:
    cmp cx, 9
    jg done_print
    
    mov si, cx
    shl si, 1          ; index -> byte offset
            
    mov ah, 2
    mov dx, [arr + si] 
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


