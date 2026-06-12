`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Module: rgb565_to_gray
// Description: RGB565 to Grayscale converter (pipeline, 1 clk latency)
//   Y = (77*R + 150*G + 29*B) >> 8
//   Output: RGB565 with R=G=B=Y (grayscale)
// Input:  pclk, vsync, href, rgb565[15:0]  (R[15:11] G[10:5] B[4:0])
// Output: pclk, vsync, href, gray_rgb565[15:0]
//////////////////////////////////////////////////////////////////////////////////

module rgb565_to_gray (
    input  wire        pclk,
    input  wire        rst_n,
    // input video stream
    input  wire        per_frame_vsync,
    input  wire        per_frame_href,
    input  wire        per_frame_clken,
    input  wire [15:0] per_img_rgb565,
    // output video stream
    output reg         post_frame_vsync,
    output reg         post_frame_href,
    output reg         post_frame_clken,
    output reg  [15:0] post_img_gray,   // RGB565 for display (R=G=B=gray)
    output reg  [7:0]  post_img_y       // 8-bit raw grayscale for processing
);

    //==========================================================
    // Stage 1: extract R, G, B from RGB565
    //==========================================================
    wire [4:0] r5 = per_img_rgb565[15:11];
    wire [5:0] g6 = per_img_rgb565[10:5];
    wire [4:0] b5 = per_img_rgb565[4:0];

    // expand to 8-bit for weighted sum
    wire [7:0] r8 = {r5, r5[2:0]};  // 5-bit -> 8-bit
    wire [7:0] g8 = {g6, g6[1:0]};  // 6-bit -> 8-bit
    wire [7:0] b8 = {b5, b5[2:0]};  // 5-bit -> 8-bit

    //==========================================================
    // Stage 2: weighted sum  Y = (77*R + 150*G + 29*B) >> 8
    //==========================================================
    // max = 77*255 + 150*255 + 29*255 = 65280, fits in 16 bits
    wire [15:0] gray_sum = 8'd77  * r8
                         + 8'd150 * g8
                         + 8'd29  * b8;

    wire [7:0] gray8 = gray_sum[15:8];  // >> 8

    // pack back into RGB565 (R=G=B=gray)
    wire [15:0] gray_rgb565 = {gray8[7:3], gray8[7:2], gray8[7:3]};

    //==========================================================
    // Stage 3: pipeline control signals (1 clk delay to match)
    //==========================================================
    always @(posedge pclk) begin
        if (!rst_n) begin
            post_frame_vsync <= 1'b0;
            post_frame_href  <= 1'b0;
            post_frame_clken <= 1'b0;
            post_img_gray    <= 16'd0;
            post_img_y       <= 8'd0;
        end else begin
            post_frame_vsync <= per_frame_vsync;
            post_frame_href  <= per_frame_href;
            post_frame_clken <= per_frame_clken;
            post_img_gray    <= gray_rgb565;
            post_img_y       <= gray8;
        end
    end

endmodule
