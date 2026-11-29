; Written by Paul Edwards and either John Dennis or Jim Nutt or both
; Released to the public domain

.model large

.code

public _dospause, _dvpause, _winpause, _dvcheck, _kbdhit, _obtkey, _dosavmem


_dospause proc

	int 28h
	ret

_dospause endp


_dvpause proc

    mov ax, 101ah
    int     15h
    mov     ax,1000h
    int     15h
    mov     ax,1025h
    int     15h
    ret
    
_dvpause endp


_winpause proc

    mov     ax,1680h
    int     2fh
    ret
    
_winpause endp


_dvcheck proc
                
    mov     cx,4445h
    mov     dx,5351h
    mov     ax,2b01h
    int     21h
    mov     dx,0
    cmp     al,0ffh
    je      No_Dv
    mov     dx,1
No_Dv:
    mov     ax,dx
    ret

_dvcheck endp


_kbdhit proc
       
    mov     ah,1
    int     16h
    jz      No_Key
    mov     ax,1
    jmp     kbdfin
No_Key:
    mov     ax,0
kbdfin:
    ret

_kbdhit endp


_obtkey proc

    mov     ah,0h
    int     16h
    cmp     al,0h
    je      endkey
    mov     ah, 0h ; must use fossil keymap, no scan code if have char
endkey:    
    ret
    
_obtkey endp


_dosavmem proc

    push    bp
    mov     bp,sp
    push    es
    push    bx
    
    mov     ah,48h
    mov     bx,0ffffh
    int     21h
    jc      nomem
    mov     es,ax
    mov     ah,49h
    int     21h
    mov     bx,0ffffh
nomem:

    mov     ax,bx
    
    pop     bx
    pop     es
    pop     bp
    ret        
_dosavmem endp    

end

