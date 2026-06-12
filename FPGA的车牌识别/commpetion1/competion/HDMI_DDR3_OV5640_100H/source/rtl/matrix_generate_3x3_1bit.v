`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Module: matrix_generate_3x3_1bit
// Description: 3x3 sliding window for 1-bit binary video stream
//   Uses line_shift_ram_1bit (BRAM-based) for 2-line delay
//   Same structure as matrix_generate_3x3_8bit but for 1-bit data
//////////////////////////////////////////////////////////////////////////////////

module matrix_generate_3x3_1bit (
    input       clk,
    input       rst_n,

    input       per_frame_vsync,
    input       per_frame_href,
    input       per_frame_clken,
    input       per_img_bit,

    output      matrix_frame_vsync,
    output      matrix_frame_href,
    output      matrix_frame_clken,
    output reg  matrix_p11,
    output reg  matrix_p12,
    output reg  matrix_p13,
    output reg  matrix_p21,
    output reg  matrix_p22,
    output reg  matrix_p23,
    output reg  matrix_p31,
    output reg  matrix_p32,
    output reg  matrix_p33
);

    //==========================================================
    // Internal signals
    //==========================================================
    wire row1_bit;   // oldest row (2 lines ago)
    wire row2_bit;   // previous row (1 line ago)
    reg  row3_bit;   // current row

    wire read_frame_href;
    wire read_frame_clken;
    reg  [1:0] per_frame_vsync_r;
    reg  [1:0] per_frame_href_r;
    reg  [1:0] per_frame_clken_r;

    //==========================================================
    // Delay control signals by 2 clocks
    //==========================================================
    assign read_frame_href    = per_frame_href_r[0];
    assign read_frame_clken   = per_frame_clken_r[0];
    assign matrix_frame_vsync = per_frame_vsync_r[1];
    assign matrix_frame_href  = per_frame_href_r[1];
    assign matrix_frame_clken = per_frame_clken_r[1];

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            per_frame_vsync_r <= 2'd0;
            per_frame_href_r  <= 2'd0;
            per_frame_clken_r <= 2'd0;
        end else begin
            per_frame_vsync_r <= {per_frame_vsync_r[0], per_frame_vsync};
            per_frame_href_r  <= {per_frame_href_r[0],  per_frame_href};
            per_frame_clken_r <= {per_frame_clken_r[0], per_frame_clken};
        end
    end

    //==========================================================
    // Latch current row
    //==========================================================
    always @(posedge clk or negedge rst_n) begin
        if (!rst_n)
            row3_bit <= 1'b0;
        else if (per_frame_clken)
            row3_bit <= per_img_bit;
    end

    //==========================================================
    // Line shift RAM
    //==========================================================
    line_shift_ram_1bit u_line_shift_ram_1bit (
        .clock          (clk),
        .clken          (per_frame_clken),
        .per_frame_href (per_frame_href),
        .shiftin        (per_img_bit),
        .taps0x         (row2_bit),
        .taps1x         (row1_bit)
    );

    //==========================================================
    // 3x3 shift register
    //==========================================================
    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            {matrix_p11, matrix_p12, matrix_p13} <= 3'b0;
            {matrix_p21, matrix_p22, matrix_p23} <= 3'b0;
            {matrix_p31, matrix_p32, matrix_p33} <= 3'b0;
        end else if (read_frame_href) begin
            if (read_frame_clken) begin
                {matrix_p11, matrix_p12, matrix_p13} <= {matrix_p12, matrix_p13, row1_bit};
                {matrix_p21, matrix_p22, matrix_p23} <= {matrix_p22, matrix_p23, row2_bit};
                {matrix_p31, matrix_p32, matrix_p33} <= {matrix_p32, matrix_p33, row3_bit};
            end
        end else begin
            {matrix_p11, matrix_p12, matrix_p13} <= 3'b0;
            {matrix_p21, matrix_p22, matrix_p23} <= 3'b0;
            {matrix_p31, matrix_p32, matrix_p33} <= 3'b0;
        end
    end

endmodule
