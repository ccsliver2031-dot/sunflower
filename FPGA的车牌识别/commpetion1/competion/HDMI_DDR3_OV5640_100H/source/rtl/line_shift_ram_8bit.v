`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Module: line_shift_ram_8bit
// Description: Dual line buffer using inferred BRAM (no Xilinx IP)
//   - taps0x: previous row (1 line delay)
//   - taps1x: row before previous (2 line delay)
//   - RAM depth: 2048 (for 1280 columns)
//   - Replaces blk_mem_gen_0 with Verilog inferred dual-port RAM
//////////////////////////////////////////////////////////////////////////////////

module line_shift_ram_8bit (
    input          clock,
    input          clken,
    input          per_frame_href,

    input   [7:0]  shiftin,
    output  [7:0]  taps0x,
    output  [7:0]  taps1x
);

    //==========================================================
    // Address counter: counts 0 ~ (H_NUM-1) during active line
    //==========================================================
    reg  [10:0] ram_rd_addr;
    reg  [2:0]  clken_dly;
    reg  [10:0] ram_rd_addr_d0;
    reg  [10:0] ram_rd_addr_d1;
    reg  [7:0]  shiftin_d0;
    reg  [7:0]  shiftin_d1;
    reg  [7:0]  shiftin_d2;
    reg  [7:0]  taps0x_d0;

    always @(posedge clock) begin
        if (per_frame_href) begin
            if (clken)
                ram_rd_addr <= ram_rd_addr + 1'b1;
        end else begin
            ram_rd_addr <= 11'd0;
        end
    end

    //==========================================================
    // Pipeline delay for write timing alignment
    //==========================================================
    always @(posedge clock) begin
        clken_dly    <= {clken_dly[1:0], clken};
        ram_rd_addr_d0 <= ram_rd_addr;
        ram_rd_addr_d1 <= ram_rd_addr_d0;
    end

    always @(posedge clock) begin
        shiftin_d0 <= shiftin;
        shiftin_d1 <= shiftin_d0;
        shiftin_d2 <= shiftin_d1;
    end

    //==========================================================
    // Line Buffer 0: stores current line, outputs previous line
    //==========================================================
    (* ram_style = "block" *)
    reg [7:0] ram0 [0:2047];

    reg [7:0] ram0_dout;

    always @(posedge clock) begin
        if (clken_dly[2])
            ram0[ram_rd_addr_d1] <= shiftin_d2;
    end

    always @(posedge clock) begin
        ram0_dout <= ram0[ram_rd_addr];
    end

    assign taps0x = ram0_dout;

    //==========================================================
    // Pipeline: delay taps0x by 1 clk to get taps0x_d0
    //==========================================================
    always @(posedge clock) begin
        taps0x_d0 <= taps0x;
    end

    //==========================================================
    // Line Buffer 1: stores previous line, outputs row before
    //==========================================================
    (* ram_style = "block" *)
    reg [7:0] ram1 [0:2047];

    reg [7:0] ram1_dout;

    always @(posedge clock) begin
        if (clken_dly[1])
            ram1[ram_rd_addr_d0] <= taps0x_d0;
    end

    always @(posedge clock) begin
        ram1_dout <= ram1[ram_rd_addr];
    end

    assign taps1x = ram1_dout;

endmodule
