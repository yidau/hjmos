.global exec
.global exit
.global fork
.global wait
.global uart
.global sleep


.global debug
.global net

.global open
.global read
.global write
.global close
.global fstat
.global mkdir
.global unlink
.global chdir
.global sbrk
.global dup

exec:
    li a7, 1
    ecall
    ret

exit:
    li a7, 2
    ecall
    ret


fork:
    li a7, 3
    ecall
    ret

wait:
    li a7, 4
    ecall
    ret


uart:
    li a7, 5
    ecall
    ret

sleep:
    li a7, 6
    ecall
    ret

net:
    li a7, 7
    ecall
    ret

open:
    li a7, 8
    ecall
    ret

read:
    li a7, 9
    ecall
    ret

write:
    li a7, 10
    ecall
    ret

close:
    li a7, 11
    ecall
    ret

fstat:
    li a7, 12
    ecall
    ret

mkdir:
    li a7, 13
    ecall
    ret

unlink:
    li a7, 14
    ecall
    ret

chdir:
    li a7, 15
    ecall
    ret

dup:
    li a7, 16
    ecall
    ret

sbrk:
    li a7, 17
    ecall
    ret

debug:
    li a7, 30
    ecall
    ret

