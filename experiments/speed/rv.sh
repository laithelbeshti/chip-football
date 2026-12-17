# Builds mini.cpp and times it on the simulated chip: rv.sh "flags" coredir [profile]
R=$(ls -d ~/.arduino15/packages/esp32/tools/esp-rv32/*/bin | tail -1)
$R/riscv32-esp-elf-g++ -std=gnu++17 $1 -march=rv32imc_zicsr_zifencei -mabi=ilp32 -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics -nostartfiles -nostdlib -mno-relax -I$2 -T ld.x -Wl,--no-warn-rwx-segments -o build/mini.elf mini.cpp -lgcc || exit 1
$R/riscv32-esp-elf-objcopy -O binary build/mini.elf build/mini.bin; $R/riscv32-esp-elf-nm -C build/mini.elf > build/mini.sym
printf "%-10s %-6s code %6d bytes: " "$1" "$3" $($R/riscv32-esp-elf-size build/mini.elf | tail -1 | awk '{print $1}'); ./build/emu build/mini.bin build/mini.sym $4
