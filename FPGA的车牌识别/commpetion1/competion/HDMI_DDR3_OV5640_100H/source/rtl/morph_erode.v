`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Module: morph_erode
// Description: Binary erosion (3x3 AND kernel)
//   Output = P11 & P12 & P13 & P21 & P22 & P23 & P31 & P32 & P33
//   Only outputs 1 if ALL 3x3 neighbors are 1 (shrinks white regions)
//   Latency: ~4 clk (3 matrix + 1 compute)
//////////////////////////////////////////////////////////////////////////////////

module morph_erode (
    input       clk,
    input       rst_n,
    input       per_frame_vsync,
    input       per_frame_href,
    input       per_frame_clken,
    input       per_img_bit,
    output      post_frame_vsync,
    output      post_frame_href,
    output      post_frame_clken,
    output      post_img_bit
);

    wire        m_vsync, m_href, m_clken;
    wire [8:0]  m;  // {p11,p12,p13,p21,p22,p23,p31,p32,p33}

    matrix_generate_3x3_1bit u_matrix (
        .clk                (clk),
        .rst_n              (rst_n),
        .per_frame_vsync    (per_frame_vsync),
        .per_frame_href     (per_frame_href),
        .per_frame_clken    (per_frame_clken),
        .per_img_bit        (per_img_bit),
        .matrix_frame_vsync (m_vsync),
        .matrix_frame_href  (m_href),
        .matrix_frame_clken (m_clken),
        .matrix_p11         (m[8]),
        .matrix_p12         (m[7]),
        .matrix_p13         (m[6]),
        .matrix_p21         (m[5]),
        .matrix_p22         (m[4]),
        .matrix_p23         (m[3]),
        .matrix_p31         (m[2]),
        .matrix_p32         (m[1]),
        .matrix_p33         (m[0])
    );

    // Erosion: all 9 pixels must be 1
    wire erode_bit = &m;

    // 1 clk pipeline for erode result + control alignment
    reg       erode_bit_r;
    reg [0:0] vsync_r, href_r, clken_r;

    assign post_frame_vsync = vsync_r[0];
    assign post_frame_href  = href_r[0];
    assign post_frame_clken = clken_r[0];
    assign post_img_bit     = post_frame_href ? erode_bit_r : 1'b0;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            erode_bit_r <= 1'b0;
            vsync_r     <= 1'd0;
            href_r      <= 1'd0;
            clken_r     <= 1'd0;
        end else begin
            erode_bit_r <= erode_bit;
            vsync_r[0]  <= m_vsync;
            href_r[0]   <= m_href;
            clken_r[0]  <= m_clken;
        end
    end

endmodule
