.model small
.stack 100h
.data
    CR equ 0Dh
    LF equ 0Ah
    n dw ?
    line dw ?
    space dw ?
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
    
    ;line = 1
    ;space = n - 1 
    
    ;while (line <= n)
    ;   i = 1
    ;   while (i <= space)
    ;       print(' ')  
    ;       i++ 
    ;   
    ;   i = 1
    ;   while (i <= line)
    ;       print('#')  
    ;       print(' ')
    ;       i++  
    ;   print(cr); print(lf)
    ;   line++
    ;   space--
    
    mov line, 1
    mov ax, n
    mov space, ax
    dec space
first:
    mov ax, n
    cmp line, ax
    jg done_first
           
    mov cx, 1
inner11:
    cmp cx, space
    jg done_inner11
            
    mov ah, 2
    mov dl, ' '
    int 21h
    
    inc cx
    jmp inner11             
done_inner11: 
    mov cx, 1
    
inner12: 
    cmp cx, line
    jg done_inner12
    
    mov ah, 2
    mov dl, '#'
    int 21h
    
    mov ah, 2
    mov dl, ' '
    int 21h  
    
    inc cx
    jmp inner12
done_inner12:
    mov ah, 2
    mov dl, CR
    int 21h
    
    mov ah, 2
    mov dl, LF
    int 21h
          
    inc line
    dec space
    
    jmp first       
done_first: 
    ;line = n
    ;space = 0 
    
    ;while (line >= 1)
    ;   i = 1
    ;   while (i <= space)
    ;       print(' ')  
    ;       i++ 
    ;   
    ;   i = 1
    ;   while (i <= line)
    ;       print('#')  
    ;       print(' ')
    ;       i++  
    ;   print(cr); print(lf)
    ;   line--
    ;   space++  
    
    mov ax, n
    mov line, ax
    mov space, 0
    
second:
    cmp line, 1
    jl done_second
           
    mov cx, 1 
inner21:
    cmp cx, space
    jg done_inner21
            
    mov ah, 2
    mov dl, ' '
    int 21h
    
    inc cx
    jmp inner21             
done_inner21: 
    mov cx, 1 
inner22:
    cmp cx, line
    jg done_inner22
    
    mov ah, 2
    mov dl, '#'
    int 21h
    
    mov ah, 2
    mov dl, ' '
    int 21h  
    
    inc cx
    jmp inner22
done_inner22:
    mov ah, 2
    mov dl, CR
    int 21h
    
    mov ah, 2
    mov dl, LF
    int 21h
    
    dec line
    inc space
    
    jmp second
done_second:
    mov ah, 4ch
    int 21h
    
main endp
end main