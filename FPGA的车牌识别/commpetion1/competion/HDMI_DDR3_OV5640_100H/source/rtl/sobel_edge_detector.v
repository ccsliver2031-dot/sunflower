`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Module: sobel_edge_detector
// Description: Sobel edge detection with |Gx|+|Gy| magnitude approximation
//   - No CORDIC IP needed (replaces Xilinx CORDIC with simple addition)
//   - 3x3 Sobel kernel, threshold-compare binary output
//   - Total latency: ~7 clk (3 matrix + 4 sobel)
//
// Sobel kernels:
//    Gx (horizontal edges)      Gy (vertical edges)
//   [ -1  0  +1 ]              [ +1  +2  +1 ]
//   [ -2  0  +2 ]              [  0   0   0 ]
//   [ -1  0  +1 ]              [ -1  -2  -1 ]
//////////////////////////////////////////////////////////////////////////////////

module sobel_edge_detector #(
    parameter SOBEL_THRESHOLD = 80  // |Gx|+|Gy| threshold (tune on board)
)(
    input       clk,
    input       rst_n,
    // input video stream (8-bit grayscale)
    input       per_frame_vsync,
    input       per_frame_href,
    input       per_frame_clken,
    input [7:0] per_img_y,
    // output binary edge map
    output      post_frame_vsync,
    output      post_frame_href,
    output      post_frame_clken,
    output      post_img_bit
);

    //==========================================================
    // 3x3 matrix wires
    //==========================================================
    wire        matrix_frame_vsync;
    wire        matrix_frame_href;
    wire        matrix_frame_clken;
    wire [7:0]  matrix_p11, matrix_p12, matrix_p13;
    wire [7:0]  matrix_p21, matrix_p22, matrix_p23;
    wire [7:0]  matrix_p31, matrix_p32, matrix_p33;

    matrix_generate_3x3_8bit u_matrix (
        .clk                (clk),
        .rst_n              (rst_n),
        .per_frame_vsync    (per_frame_vsync),
        .per_frame_href     (per_frame_href),
        .per_frame_clken    (per_frame_clken),
        .per_img_y          (per_img_y),
        .matrix_frame_vsync (matrix_frame_vsync),
        .matrix_frame_href  (matrix_frame_href),
        .matrix_frame_clken (matrix_frame_clken),
        .matrix_p11         (matrix_p11),
        .matrix_p12         (matrix_p12),
        .matrix_p13         (matrix_p13),
        .matrix_p21         (matrix_p21),
        .matrix_p22         (matrix_p22),
        .matrix_p23         (matrix_p23),
        .matrix_p31         (matrix_p31),
        .matrix_p32         (matrix_p32),
        .matrix_p33         (matrix_p33)
    );

    //==========================================================
    // Step 1: Gy = |(P13+2*P23+P33) - (P11+2*P21+P31)|
    //==========================================================
    reg [9:0] gy_pos, gy_neg;
    reg [9:0] gy_data;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            gy_pos  <= 10'd0;
            gy_neg  <= 10'd0;
            gy_data <= 10'd0;
        end else begin
            gy_pos  <= matrix_p13 + {matrix_p23, 1'b0} + matrix_p33;
            gy_neg  <= matrix_p11 + {matrix_p21, 1'b0} + matrix_p31;
            gy_data <= (gy_pos >= gy_neg) ? (gy_pos - gy_neg) : (gy_neg - gy_pos);
        end
    end

    //==========================================================
    // Step 2: Gx = |(P11+2*P12+P13) - (P31+2*P32+P33)|
    //==========================================================
    reg [9:0] gx_pos, gx_neg;
    reg [9:0] gx_data;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            gx_pos  <= 10'd0;
            gx_neg  <= 10'd0;
            gx_data <= 10'd0;
        end else begin
            gx_pos  <= matrix_p11 + {matrix_p12, 1'b0} + matrix_p13;
            gx_neg  <= matrix_p31 + {matrix_p32, 1'b0} + matrix_p33;
            gx_data <= (gx_pos >= gx_neg) ? (gx_pos - gx_neg) : (gx_neg - gx_pos);
        end
    end

    //==========================================================
    // Step 3: magnitude = |Gx| + |Gy|  (replaces sqrt(Gx²+Gy²))
    //==========================================================
    reg [10:0] magnitude;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n)
            magnitude <= 11'd0;
        else
            magnitude <= gx_data + gy_data;
    end

    //==========================================================
    // Step 4: threshold compare
    //==========================================================
    reg post_img_bit_r;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n)
            post_img_bit_r <= 1'b0;
        else if (magnitude >= SOBEL_THRESHOLD)
            post_img_bit_r <= 1'b1;
        else
            post_img_bit_r <= 1'b0;
    end

    //==========================================================
    // Control signal pipeline (4 stages post-matrix = bit[6])
    //==========================================================
    reg [6:0] frame_vsync_r;
    reg [6:0] frame_href_r;
    reg [6:0] frame_clken_r;

    assign post_frame_vsync = frame_vsync_r[6];
    assign post_frame_href  = frame_href_r[6];
    assign post_frame_clken = frame_clken_r[6];
    assign post_img_bit     = post_frame_href ? post_img_bit_r : 1'b0;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            frame_vsync_r <= 7'd0;
            frame_href_r  <= 7'd0;
            frame_clken_r <= 7'd0;
        end else begin
            frame_vsync_r <= {frame_vsync_r[5:0], matrix_frame_vsync};
            frame_href_r  <= {frame_href_r[5:0],  matrix_frame_href};
            frame_clken_r <= {frame_clken_r[5:0], matrix_frame_clken};
        end
    end

endmodule
