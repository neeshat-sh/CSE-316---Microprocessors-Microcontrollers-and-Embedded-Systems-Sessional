.model small
.stack 100h
.data
    n dw 8
    arr db 1,3,5,2,9,2,3,10
.code
main proc
    mov ax, @data
    mov ds, ax
    
    ;int n = 8
    ;i = 0, j = n - 1
    ;while(i != j)
    ;   tmp1 = arr[i]
    ;   tmp2 = arr[j]
    ;   arr[i] = tmp2
    ;   arr[j] = tmp1
    ;   i++
    ;   j--
    
    mov si, 0 ; i
    mov di, n ; j
    dec di
    
keep_looping:
    cmp si, di
    jge done_swapping
    
    xor ax, ax
    mov ah, [arr + si]
    mov al, [arr + di]
    
    mov [arr + si], al
    mov [arr + di], ah
    
    inc si
    dec di
    jmp keep_looping

done_swapping: 
    ;i = 0
    ;while (i < n)
    ;   print(arr[i])
    ;   print(' ')
    
    mov si, 0
keep_printing:
    cmp si, n
    jge done_printing
          
    xor ax, ax   
    xor dx, dx
    mov al, [arr + si] 
    
    mov bx, 10
    div bx
    
    ; dx ===> units digit
    ; ax ===> tens digit
    
    mov cx, dx
    mov bx, ax
    
    cmp bx, 0
    je print_units_digit
                  
    xor dx, dx
    add bx, '0'
    mov dl, bl
    
    mov ah, 2
    int 21h
print_units_digit:
    add cx, '0'
    xor dx, dx
    mov dl, cl
    
    mov ah, 2
    int 21h
    
    mov ah, 2
    mov dl, ' '
    int 21h 
    
    inc si
    jmp keep_printing
done_printing:    
    mov ah, 4ch
    int 21h
    
main endp
end main