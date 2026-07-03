#include "svdpi.h"
#include "Vtb_top_verilator__Dpi.h"
#include "Vtb_top_verilator.h"
#include "verilated_vcd_c.h"
#include "verilated.h"

#include <iostream>
#include <iomanip>
#include <fstream>
#include <exception>
#include <cstdio>
#include <cstdint>
#include <cerrno>
#include <cstring>
#include <string>

void dump_memory();
double sc_time_stamp();

extern "C" void sr_emit_ddr_word(unsigned int addr, const svBitVecVal* data);
extern "C" int sr_preload_open_from_plusargs();
extern "C" int sr_preload_next(unsigned int* addr, svBitVecVal* data);

static vluint64_t t = 0;
Vtb_top_verilator *top;
static int g_argc = 0;
static char **g_argv = nullptr;
static std::ifstream g_sr_preload_file;

int main(int argc, char **argv, char **env)
{
    g_argc = argc;
    g_argv = argv;

#ifdef MCY
    int mutidx = 0;
    for (int i = 1; i < argc; i++)
    {
      if (!strcmp(argv[i], "--mutidx") && i+1 < argc)
      {
        i++;
        std::string s(argv[i]);
        mutidx = std::stoi(s);
      }
    }
#endif

    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);
    top = new Vtb_top_verilator();

    svSetScope(svGetScopeFromName(
        "TOP.tb_top_verilator.cv32e40p_tb_wrapper_i.ram_i.dp_ram_i"));
    Verilated::scopesDump();

#ifdef VCD_TRACE
    VerilatedVcdC *tfp = new VerilatedVcdC;
    top->trace(tfp, 99);
    tfp->open("verilator_tb.vcd");
#endif
    top->fetch_enable_i = 1;
    top->clk_i          = 0;
    top->rst_ni         = 0;

    top->eval();
    dump_memory();

#ifdef MCY
    svSetScope(svGetScopeFromName(
        "TOP.tb_top_verilator.cv32e40p_tb_wrapper_i.riscv_core_i.ex_stage_i.alu_i.int_div.div_i"));
    svLogicVecVal idx = {0};
    idx.aval = mutidx;
    set_mutidx(&idx);
    std::cout << "[tb_top_verilator] mutsel = " << idx.aval << "\n";
#endif

    while (!Verilated::gotFinish()) {
        if (t > 40)
            top->rst_ni = 1;
        top->clk_i = !top->clk_i;
        top->eval();
#ifdef VCD_TRACE
        tfp->dump(t);
#endif
        t += 5;
    }
#ifdef VCD_TRACE
    tfp->close();
#endif
    delete top;
    exit(0);
}

double sc_time_stamp()
{
    return t;
}

void dump_memory()
{
    errno = 0;
    std::ofstream mem_file;
    svLogicVecVal addr = {0};

    mem_file.exceptions(std::ofstream::failbit | std::ofstream::badbit);
    try {
        mem_file.open("memory_dump.bin");
        for (size_t i = 0; i < 1048576; i++) {
            addr.aval    = i;
            uint32_t val = read_byte(&addr);
            //uint32_t val = read_byte(&addr.aval);  // mike@openhwgroup.org: if the above line fails to compile on your system, try this line
            mem_file << std::setfill('0') << std::setw(2) << std::hex << val
                     << std::endl;
        }
        mem_file.close();

        std::cout << "[tb_top_verilator] finished dumping memory" << std::endl;

    } catch (std::ofstream::failure e) {
        std::cerr << "[tb_top_verilator] exception opening/reading/closing file memory_dump.bin\n";
    }
}

extern "C" void sr_emit_ddr_word(unsigned int addr, const svBitVecVal* data)
{
    std::cout << "[SR_DDR] addr=" << std::setfill('0') << std::setw(8)
              << std::hex << addr << " data=";
    for (int word = 3; word >= 0; --word) {
        std::cout << std::setfill('0') << std::setw(8) << std::hex
                  << static_cast<uint32_t>(data[word]);
    }
    std::cout << std::dec << std::endl;
}

extern "C" int sr_preload_open_from_plusargs()
{
    const char* prefix = "+sr_preload=";
    const size_t prefix_len = std::strlen(prefix);
    for (int i = 1; i < g_argc; ++i) {
        if (std::strncmp(g_argv[i], prefix, prefix_len) == 0) {
            const std::string path(g_argv[i] + prefix_len);
            if (g_sr_preload_file.is_open()) {
                g_sr_preload_file.close();
            }
            g_sr_preload_file.clear();
            g_sr_preload_file.open(path);
            if (!g_sr_preload_file) {
                std::cerr << "[SR_PRELOAD] failed_open path=" << path << std::endl;
                return 0;
            }
            std::cout << "[SR_PRELOAD] open path=" << path << std::endl;
            return 1;
        }
    }
    std::cerr << "[SR_PRELOAD] missing +sr_preload=<path>" << std::endl;
    return 0;
}

extern "C" int sr_preload_next(unsigned int* addr, svBitVecVal* data)
{
    if (!g_sr_preload_file.is_open()) {
        return 0;
    }

    std::string addr_hex;
    std::string data_hex;
    if (!(g_sr_preload_file >> addr_hex >> data_hex)) {
        g_sr_preload_file.close();
        return 0;
    }

    *addr = static_cast<unsigned int>(std::stoul(addr_hex, nullptr, 16));
    if (data_hex.size() < 32) {
        data_hex.insert(0, 32 - data_hex.size(), '0');
    }
    if (data_hex.size() > 32) {
        data_hex = data_hex.substr(data_hex.size() - 32);
    }

    for (int word = 0; word < 4; ++word) {
        const size_t start = 32 - static_cast<size_t>((word + 1) * 8);
        data[word] = static_cast<svBitVecVal>(
            std::stoul(data_hex.substr(start, 8), nullptr, 16));
    }
    return 1;
}
