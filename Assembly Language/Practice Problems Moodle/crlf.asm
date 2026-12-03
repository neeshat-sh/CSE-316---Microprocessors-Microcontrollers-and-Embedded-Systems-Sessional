.model small
.stack 100h
.data
    crlf db 0dh, 0ah, '$'
    
.code
main proc
    
    mov ax, @data
    mov ds, ax
    
    mov ah, 9
    lea dx, crlf
    int 21h
    
    mov ah, 2      
    mov dl, 'h'      
    int 21h
          
    mov ah, 4ch
    int 21h
        
main endp
end main