`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Module: line_shift_ram_1bit
// Description: Dual line buffer for 1-bit binary data
//   Uses 8-bit wide inferred BRAM (bit[0] only) for reliable synthesis.
//   - taps0x: previous row (1 line delay)
//   - taps1x: row before previous (2 line delay)
//   - RAM depth: 2048 (for 1280 columns)
//////////////////////////////////////////////////////////////////////////////////

module line_shift_ram_1bit (
    input      clock,
    input      clken,
    input      per_frame_href,

    input      shiftin,
    output     taps0x,
    output     taps1x
);

    reg [10:0] ram_rd_addr;
    reg [1:0]  clken_dly;
    reg [10:0] ram_rd_addr_d0;
    reg        shiftin_d0, shiftin_d1;

    // Address counter: counts during active line
    always @(posedge clock) begin
        if (per_frame_href) begin
            if (clken)
                ram_rd_addr <= ram_rd_addr + 1'b1;
        end else begin
            ram_rd_addr <= 11'd0;
        end
    end

    // Write timing: 2 cycle delay to match read latency
    always @(posedge clock) begin
        clken_dly      <= {clken_dly[0], clken};
        ram_rd_addr_d0 <= ram_rd_addr;
    end

    always @(posedge clock) begin
        shiftin_d0 <= shiftin;
        shiftin_d1 <= shiftin_d0;
    end

    //==========================================================
    // Line Buffer 0: 8-bit wide BRAM, bit[0] = 1-bit data
    //   Write: current line data (2 clk delayed)
    //   Read:  previous line (ram0_dout = taps0x)
    //==========================================================
    (* ram_style = "block" *)
    reg [7:0] ram0 [0:2047];
    reg [7:0] ram0_dout;

    always @(posedge clock) begin
        if (clken_dly[1])
            ram0[ram_rd_addr_d0] <= {7'd0, shiftin_d1};
    end

    always @(posedge clock) begin
        ram0_dout <= ram0[ram_rd_addr];
    end

    assign taps0x = ram0_dout[0];

    //==========================================================
    // Pipeline: delay taps0x by 1 clk to get taps0x_d0
    //==========================================================
    reg [0:0] taps0x_d0;
    always @(posedge clock) begin
        taps0x_d0 <= taps0x;
    end

    //==========================================================
    // Line Buffer 1: 8-bit wide BRAM, bit[0] = 1-bit data
    //   Write: taps0x (previous line data, 2 clk delayed from input)
    //   Read:  line before previous (ram1_dout = taps1x)
    //==========================================================
    (* ram_style = "block" *)
    reg [7:0] ram1 [0:2047];
    reg [7:0] ram1_dout;

    always @(posedge clock) begin
        if (clken_dly[0]) // wait, if clken_dly[1] is used for ram0, ram1 should also use matching delays.
            // Actually, in 8-bit version: clken_dly[1], ram_rd_addr_d0, taps0x_d0.
            // Let's match it to 1-clock delay: clken_dly[0] uses ram_rd_addr_d0.
            ram1[ram_rd_addr_d0] <= {7'd0, taps0x_d0};
    end

    always @(posedge clock) begin
        ram1_dout <= ram1[ram_rd_addr];
    end

    assign taps1x = ram1_dout[0];

endmodule
