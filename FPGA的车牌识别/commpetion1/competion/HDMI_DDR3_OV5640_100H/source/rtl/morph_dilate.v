`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Module: morph_dilate
// Description: Binary dilation (3x3 OR kernel)
//   Output = P11 | P12 | P13 | P21 | P22 | P23 | P31 | P32 | P33
//   Outputs 1 if ANY 3x3 neighbor is 1 (expands white regions)
//   Latency: ~4 clk (3 matrix + 1 compute)
//////////////////////////////////////////////////////////////////////////////////

module morph_dilate (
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
    wire [8:0]  m;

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

    // Dilation: any 1 of 9 pixels being 1 -> output 1
    wire dilate_bit = |m;

    // 1 clk pipeline
    reg       dilate_bit_r;
    reg [0:0] vsync_r, href_r, clken_r;

    assign post_frame_vsync = vsync_r[0];
    assign post_frame_href  = href_r[0];
    assign post_frame_clken = clken_r[0];
    assign post_img_bit     = post_frame_href ? dilate_bit_r : 1'b0;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            dilate_bit_r <= 1'b0;
            vsync_r      <= 1'd0;
            href_r       <= 1'd0;
            clken_r      <= 1'd0;
        end else begin
            dilate_bit_r <= dilate_bit;
            vsync_r[0]   <= m_vsync;
            href_r[0]    <= m_href;
            clken_r[0]   <= m_clken;
        end
    end

endmodule
