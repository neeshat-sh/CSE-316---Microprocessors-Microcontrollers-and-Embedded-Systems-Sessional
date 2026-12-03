.model small
.stack 100h
.data   
    n DW 5
    arr DW 10, 10, 10, 10, 10
    asc DB 'ascending', '$'
    desc DB 'descending', '$'
    neither DB 'not sorted', '$'
    both DB 'all equal', '$'
    
    asc_flag DW 1
    desc_flag DW 1
    
.code   
main proc
    mov ax, @data
    mov ds, ax
        
    ; asc_flag = 1, desc_flag = 1
    ; int i = 0
    ; while (i < n - 1)
    ;   a = 2i
    ;   b = 2(i + 1)
    ;   if (arr[a] <= arr[b])
    ;       if (arr[a] < arr[b])
    ;           desc_flag = 0 
    ;   else 
    ;       asc_flag = 0
    ;   if (desc_flag == 0 and asc_flag == 0)
    ;       jmp label print_unsorted
    ;   i++                 
    
    mov cx, 0 ; cx = i
    
keep_checking:
    mov bx, n
    dec bx ; bx = n - 1
    cmp cx, bx
    
    jge done_checking
    
    mov si, cx
    shl si, 1
    
    mov ax, [arr + si] ; ax = arr[a]
    
    mov si, cx
    inc si
    shl si, 1
    mov bx, [arr + si] ; bx = arr[b]
    
    cmp ax, bx
    jg greater
    
    cmp ax, bx
    je next
    
    mov desc_flag, 0
    jmp check_unsorted

greater:
    mov asc_flag, 0
    
check_unsorted:
    cmp asc_flag, 0
    jne next
    cmp desc_flag, 0
    je print_unsorted
next: 
    inc cx
    jmp keep_checking
        
done_checking:
    ; if ( asc_flag == 1 and desc_flag == 1)
    ;   jmp label print_all_equal
    cmp asc_flag, 1
    jne print_descending
    
    cmp desc_flag, 1
    je print_all_equal
    
    mov ah, 9
    lea dx, asc
    int 21h    
    
    jmp dos_exit 

print_all_equal:
    mov ah, 9
    lea dx, both
    int 21h    
    
    jmp dos_exit    
    
print_descending:
    mov ah, 9
    lea dx, desc
    int 21h    
    
    jmp dos_exit
print_unsorted:
    mov ah, 9
    lea dx, neither
    int 21h
        
dos_exit:
    mov ah, 4ch
    int 21h

main endp
end main
