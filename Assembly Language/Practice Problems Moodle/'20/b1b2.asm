.model small
.stack 100h
.data
    str DB 'uyhitnae', '$'
    vowels DW 0
    consonants DW 0   
    
    digits DW ?
.code
main proc
    
    mov ax, @data
    mov ds, ax
    
    lea si, str
    
check:
    cmp byte ptr [si], '$'
    je done_checking
    
    cmp byte ptr [si], 'a'
    je vowel
    cmp byte ptr [si], 'e'
    je vowel
    cmp byte ptr [si], 'i'
    je vowel
    cmp byte ptr [si], 'o'
    je vowel
    cmp byte ptr [si], 'u'
    je vowel
    
    inc consonants
    jmp next
    
vowel:
    inc vowels
next:
    inc si
    jmp check     
done_checking:
    
    mov bx, 10
    mov ax, vowels
    mov digits, 0  
    
get_next_digit_v:
    cmp ax, 0
    je done_v
    
    xor dx, dx
    div bx
    inc digits
    
    push dx
    jmp get_next_digit_v
done_v: 
    mov cx, 0
    
print_v:
    cmp cx, digits
    jge done_print_v
    
    xor dx, dx
    pop dx
    add dl, '0'
    mov ah, 2
    int 21h
    
    inc cx 
    jmp print_v
    
done_print_v: 
    mov ah, 2
    mov dl, 0dh
    int 21h
    mov dl, 0ah
    int 21h
    
    mov bx, 10
    mov ax, consonants
    mov digits, 0  
    
    
    
get_next_digit_c:
    cmp ax, 0
    je done_c
     
    xor dx, dx
    div bx
    inc digits
    
    push dx
    jmp get_next_digit_c
done_c: 
    mov cx, 0
    
print_c:
    cmp cx, digits
    jge done_print_c
    
    xor dx, dx
    pop dx
    add dl, '0'
    mov ah, 2
    int 21h
    
    inc cx                 
    jmp print_c   
    
              
done_print_c:             
    mov ah, 4ch
    int 21h
    
main endp
end main