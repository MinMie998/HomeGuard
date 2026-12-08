        AREA |.text|, CODE, READONLY
        THUMB
        EXPORT OtaJump
OtaJump
        MSR     MSP, r0
        BX      r1
        END
