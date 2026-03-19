from building import *
import os

cwd = GetCurrentDir()
group = []
src = []
path = [cwd + '/inc', cwd + '/ports']

if GetDepend('YMODBUS_USING'):
    src += ['src/ymodbus_core.c', 'src/ymodbus_utils.c']

if GetDepend('YMODBUS_USING_MASTER'):
    src += ['src/ymodbus_master.c']

if GetDepend('YMODBUS_USING_SLAVE'):
    src += ['src/ymodbus_slave.c', 'src/ymodbus_registers.c']

group = DefineGroup('YModBus', src, depend = [''], CPPPATH = path)

Return('group')
