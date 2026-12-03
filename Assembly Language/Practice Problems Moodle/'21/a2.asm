.model small
.stack 100h
.data
     CR equ 0Dh
     LF equ 0Ah
     
     n dw ?
     arr dw 50 DUP(?)
     key dw ?
     cnt dw 0
     
.code 
main proc  
    mov ax, @data
    mov ds, ax
    
    ; ---- input n ----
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
    
    ; ---- input n array elements ----
    mov cx, 0
    mov bx, 0 ; bx ===> byte offset

    arr_input_loop:
        cmp cx, n
        jge skip_arr_input_loop
        
        mov ah, 1
        int 21h
        and ax, 000Fh
        mov [arr + bx], ax
        
        mov ah, 2
        mov dl, ' '
        int 21h
        
        add bx, 2
        inc cx
        jmp arr_input_loop
        
    skip_arr_input_loop:
        mov ah, 2
        mov dl, CR
        int 21h
        mov ah, 2
        mov dl, LF
        int 21h
        
        ; ---- input key ----
        mov ah, 1
        int 21h
        and ax, 000Fh
        mov key, ax 
        
        mov ah, 2
        mov dl, CR
        int 21h
        mov ah, 2
        mov dl, LF
        int 21h
        
        ; ---- search array for key ----
        mov cnt, 0
        mov cx, 0
        mov bx, 0
        
    search_loop:
        cmp cx, n
        jge skip_search_loop
        
        mov dx, [arr + bx] 
        cmp dx, key
        jne no_match
        inc cnt
        
        no_match:
        add bx, 2
        inc cx 
        jmp search_loop
        
    skip_search_loop:
        mov ax, cnt
        add ax, '0'
        mov dl, al
        mov ah, 2
        int 21h
        
        mov ah, 4ch   
        int 21h
        
main endp
end main



