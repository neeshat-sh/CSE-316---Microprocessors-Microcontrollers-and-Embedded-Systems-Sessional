.model small
.stack 100h
.data
    n db 10
    arr db 1,3,10,12,4,6,2,9,11,7
    highest db 0
    second_highest db 0
.code
main proc
    mov ax, @data
    mov ds, ax
    
    mov cl, 0
    mov si, 0
    find_loop:
        cmp cl, n
        jge done
        
        mov bl, [arr + si]
        cmp bl, highest
        jle check_second
        
        mov al, highest
        mov second_highest, al
        mov highest, bl
        
    check_second:
        cmp bl, second_highest
        jle endif
        cmp bl, highest
        je endif
        mov second_highest, bl
        
    endif:
        inc cl 
        inc si
        jmp find_loop
    done:
        xor ax, ax
        mov al, second_highest
        
        mov dl, 10
        div dl
        
        ; ah ==> units digit, al ==> tens digit
        mov bh, ah
        add bh, '0'
        mov bl, al 
        add bl, '0'
        
        mov ah, 2
        mov dl, bl
        int 21h
        
        mov ah, 2
        mov dl, bh
        int 21h
         
        mov ah, 4ch
        int 21h
        
main endp
end main