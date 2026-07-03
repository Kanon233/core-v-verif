// Copyright 2018 Robert Balas <balasr@student.ethz.ch>
// Copyright and related rights are licensed under the Solderpad Hardware
// License, Version 0.51 (the "License"); you may not use this file except in
// compliance with the License.  You may obtain a copy of the License at
// http://solderpad.org/licenses/SHL-0.51. Unless required by applicable law
// or agreed to in writing, software, hardware and materials distributed under
// this License is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
// CONDITIONS OF ANY KIND, either express or implied. See the License for the
// specific language governing permissions and limitations under the License.

// Wrapper for a CV32E40P testbench, containing CV32E40P, Memory and stdout peripheral
// Contributor: Robert Balas <balasr@student.ethz.ch>
// Module renamed from riscv_wrapper to cv32e40p_tb_wrapper because (1) the
// name of the core changed, and (2) the design has a cv32e40p_wrapper module.
//
// SPDX-License-Identifier: Apache-2.0 WITH SHL-0.51

import sr_common_pkg::*;

import "DPI-C" function void sr_emit_ddr_word(input int unsigned addr,
                                              input bit [127:0] data);
import "DPI-C" function int sr_preload_open_from_plusargs();
import "DPI-C" function int sr_preload_next(output int unsigned addr,
                                            output bit [127:0] data);

module cv32e40p_tb_wrapper
    #(parameter // Parameters used by TB
                INSTR_RDATA_WIDTH = 32,
                RAM_ADDR_WIDTH    = 20,
                BOOT_ADDR         = 'h80,
                DM_HALTADDRESS    = 32'h1A11_0800,
                HART_ID           = 32'h0000_0000,
                // Parameters used by DUT
                PULP_XPULP        = 0,
                PULP_CLUSTER      = 0,
                FPU               = 0,
                PULP_ZFINX        = 0,
                NUM_MHPMCOUNTERS  = 1
    )
    (input logic         clk_i,
     input logic         rst_ni,

     input logic         fetch_enable_i,
     output logic        tests_passed_o,
     output logic        tests_failed_o,
     output logic [31:0] exit_value_o,
     output logic        exit_valid_o);

    // signals connecting core to memory
    logic                         instr_req;
    logic                         instr_gnt;
    logic                         instr_rvalid;
    logic [31:0]                  instr_addr;
    logic [INSTR_RDATA_WIDTH-1:0] instr_rdata;

    logic                         data_req;
    logic                         data_gnt;
    logic                         data_rvalid;
    logic [31:0]                  data_addr;
    logic                         data_we;
    logic [3:0]                   data_be;
    logic [31:0]                  data_rdata;
    logic [31:0]                  data_wdata;

    // signals to debug unit
    logic                         debug_req;
    logic                         debug_havereset_o;
    logic                         debug_running_o;
    logic                         debug_halted_o;
    logic                         core_sleep_o;

    // irq signals (not used)
    logic [0:31]                  irq;
    logic [0:4]                   irq_id_in;
    logic                         irq_ack;
    logic [0:4]                   irq_id_out;
    logic                         irq_sec;

    logic [SR_ADDR_W-1:0]         sr_init_ddr_addr;
    logic                         sr_init_ddr_wr_en;
    logic [127:0]                 sr_init_ddr_data;
    logic [15:0]                  sr_init_ddr_be;
    logic [SR_ADDR_W-1:0]         sr_dbg_ddr_addr;
    logic [127:0]                 sr_dbg_ddr_data;
    logic                         sr_busy;
    string                        sr_preload_path;
    logic                         sr_preload_done = 1'b0;


    // interrupts (only timer for now)
    assign irq_sec     = '0;

//    // core log reports parameter usage and illegal instructions to the logfile
//    // MIKET: commenting out as the cv32e40p RTL wrapper does this as well.
//    cv32e40p_core_log
//     #(
//          .PULP_XPULP            ( PULP_XPULP            ),
//          .PULP_CLUSTER          ( PULP_CLUSTER          ),
//          .FPU                   ( FPU                   ),
//          .PULP_ZFINX            ( PULP_ZFINX            ),
//          .NUM_MHPMCOUNTERS      ( NUM_MHPMCOUNTERS      ))
//    core_log_i(
//          .clk_i              ( cv32e40p_core_i.id_stage_i.clk              ),
//          .is_decoding_i      ( cv32e40p_core_i.id_stage_i.is_decoding_o    ),
//          .illegal_insn_dec_i ( cv32e40p_core_i.id_stage_i.illegal_insn_dec ),
//          .hart_id_i          ( cv32e40p_core_i.hart_id_i                   ),
//          .pc_id_i            ( cv32e40p_core_i.pc_id                       )
//      );

    // instantiate the core
    cv32e40p_top #(
                 .COREV_PULP       (PULP_XPULP),
                 .COREV_CLUSTER    (PULP_CLUSTER),
                 .FPU              (FPU),
                 .ZFINX            (PULP_ZFINX),
                 .NUM_MHPMCOUNTERS (NUM_MHPMCOUNTERS)
                )
    cv32e40p_core_i
        (
         .clk_i                  ( clk_i                 ),
         .rst_ni                 ( rst_ni                ),

         .pulp_clock_en_i        ( '1                    ),
         .scan_cg_en_i           ( '0                    ),

         .boot_addr_i            ( BOOT_ADDR             ),
         .mtvec_addr_i           ( '0                    ),
         .dm_halt_addr_i         ( DM_HALTADDRESS        ),
         .hart_id_i              ( HART_ID               ),
         .dm_exception_addr_i    ( DM_HALTADDRESS        ),

         .instr_req_o            ( instr_req             ),
         .instr_gnt_i            ( instr_gnt             ),
         .instr_rvalid_i         ( instr_rvalid          ),
         .instr_addr_o           ( instr_addr            ),
         .instr_rdata_i          ( instr_rdata           ),

         .data_req_o             ( data_req              ),
         .data_gnt_i             ( data_gnt              ),
         .data_rvalid_i          ( data_rvalid           ),
         .data_we_o              ( data_we               ),
         .data_be_o              ( data_be               ),
         .data_addr_o            ( data_addr             ),
         .data_wdata_o           ( data_wdata            ),
         .data_rdata_i           ( data_rdata            ),

         // Interrupts verified in UVM environment
         .irq_i                  ( {32{1'b0}}            ),
         .irq_ack_o              ( irq_ack               ),
         .irq_id_o               ( irq_id_out            ),

         .debug_req_i            ( debug_req             ),
         .debug_havereset_o      ( debug_havereset_o     ),
         .debug_running_o        ( debug_running_o       ),
         .debug_halted_o         ( debug_halted_o        ),

         .fetch_enable_i         ( fetch_enable_i && sr_preload_done ),
         .core_sleep_o           ( core_sleep_o          ),
         .sr_init_ddr_addr_i     ( sr_init_ddr_addr      ),
         .sr_init_ddr_wr_en_i    ( sr_init_ddr_wr_en     ),
         .sr_init_ddr_data_i     ( sr_init_ddr_data      ),
         .sr_init_ddr_be_i       ( sr_init_ddr_be        ),
         .sr_dbg_ddr_addr_i      ( sr_dbg_ddr_addr       ),
         .sr_dbg_ddr_data_o      ( sr_dbg_ddr_data       ),
         .sr_busy_o              ( sr_busy               )
       );

    // this handles read to RAM and memory mapped pseudo peripherals
    mm_ram
        #(.RAM_ADDR_WIDTH (RAM_ADDR_WIDTH),
          .INSTR_RDATA_WIDTH (INSTR_RDATA_WIDTH))
    ram_i
        (.clk_i          ( clk_i                                     ),
         .rst_ni         ( rst_ni                                    ),
         .dm_halt_addr_i ( DM_HALTADDRESS                            ),

         .instr_req_i    ( instr_req                                 ),
         .instr_addr_i   ( { {10{1'b0}},
                             instr_addr[RAM_ADDR_WIDTH-1:0]
                           }                                         ),
         .instr_rdata_o  ( instr_rdata                               ),
         .instr_rvalid_o ( instr_rvalid                              ),
         .instr_gnt_o    ( instr_gnt                                 ),

         .data_req_i     ( data_req                                  ),
         .data_addr_i    ( data_addr                                 ),
         .data_we_i      ( data_we                                   ),
         .data_be_i      ( data_be                                   ),
         .data_wdata_i   ( data_wdata                                ),
         .data_rdata_o   ( data_rdata                                ),
         .data_rvalid_o  ( data_rvalid                               ),
         .data_gnt_o     ( data_gnt                                  ),

         .irq_id_i       ( irq_id_out                                ),
         .irq_ack_i      ( irq_ack                                   ),
         .irq_o          ( irq                                       ),

         .debug_req_o    ( debug_req                                 ),

         .pc_core_id_i   ( cv32e40p_core_i.core_i.pc_id              ),

         .tests_passed_o ( tests_passed_o                            ),
         .tests_failed_o ( tests_failed_o                            ),
         .exit_valid_o   ( exit_valid_o                              ),
         .exit_value_o   ( exit_value_o                              ));

    task automatic sr_ddr_preload(input string hex_path);
        int unsigned word_addr_u;
        logic [SR_ADDR_W-1:0] word_addr;
        bit [127:0] word_data_b;
        logic [127:0] word_data;
        begin
            if (sr_preload_open_from_plusargs() == 0) begin
                $fatal(1, "[SR] failed to open preload hex");
            end

            sr_init_ddr_wr_en = 1'b0;
            sr_init_ddr_addr  = '0;
            sr_init_ddr_data  = '0;
            sr_init_ddr_be    = '0;
            @(posedge clk_i);

            while (sr_preload_next(word_addr_u, word_data_b) != 0) begin
                word_addr = SR_ADDR_W'(word_addr_u);
                word_data = word_data_b;
                sr_init_ddr_addr  = word_addr;
                sr_init_ddr_data  = word_data;
                sr_init_ddr_be    = 16'hffff;
                sr_init_ddr_wr_en = 1'b1;
                @(posedge clk_i);
                sr_init_ddr_wr_en = 1'b0;
                @(posedge clk_i);
            end
            sr_init_ddr_addr = '0;
            sr_init_ddr_data = '0;
            sr_init_ddr_be   = '0;
        end
    endtask

    task automatic sr_ddr_dump(input logic [SR_ADDR_W-1:0] addr,
                               output logic [127:0] data);
        begin
            sr_dbg_ddr_addr = addr;
            @(posedge clk_i);
            @(posedge clk_i);
            data = sr_dbg_ddr_data;
        end
    endtask

    initial begin : sr_tb_init
        logic [SR_ADDR_W-1:0] dump_addr;
        int dump_count;
        logic [127:0] dump_data;
        sr_init_ddr_addr  = '0;
        sr_init_ddr_wr_en = 1'b0;
        sr_init_ddr_data  = '0;
        sr_init_ddr_be    = '0;
        sr_dbg_ddr_addr   = '0;

        wait(rst_ni == 1'b1);
        repeat (2) @(posedge clk_i);

        if ($value$plusargs("sr_preload=%s", sr_preload_path)) begin
            $display("[SR] preload %s", sr_preload_path);
            sr_ddr_preload(sr_preload_path);
        end
        sr_preload_done = 1'b1;
        if (1'b0) begin
        end

        if ($value$plusargs("sr_dump_addr=%h", dump_addr)) begin
            int dump_after_runs;
            if (!$value$plusargs("sr_dump_count=%d", dump_count)) begin
                dump_count = 1;
            end
            if (!$value$plusargs("sr_dump_after_runs=%d", dump_after_runs)) begin
                dump_after_runs = 1;
            end
            // Wait for N rising edges of sr_stream_top.done_o (one per real
            // backend completion). The frontend's run_done_seen_q has spurious
            // rising edges due to the START race (Codex diagnosis: stale top_done
            // gets re-latched on the first cycle after START), so it is unsafe
            // to count. done_o tracks done_q which is cleared on start_i and set
            // on actual completion -> exactly N rising edges per N STARTs.
            repeat (dump_after_runs) @(posedge cv32e40p_core_i.u_sr_coprocessor.u_rv_ctrl_frontend.u_sr_stream_top.done_o);
            // Allow DDR write pipeline to drain after final real completion.
            repeat (500) @(posedge clk_i);
            for (int i = 0; i < dump_count; i++) begin
                sr_ddr_dump(dump_addr + SR_ADDR_W'(i), dump_data);
                $display("[SR] ddr[%0h] = %032h", dump_addr + i, dump_data);
                sr_emit_ddr_word(dump_addr + i, dump_data);
            end
        end
    end

endmodule // cv32e40p_tb_wrapper
