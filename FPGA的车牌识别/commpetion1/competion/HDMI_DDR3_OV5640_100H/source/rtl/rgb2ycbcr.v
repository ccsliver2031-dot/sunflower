`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Module: rgb2ycbcr
// Description: RGB888 to YCbCr color space conversion (3 clk pipeline)
//   Y  = ( 77*R + 150*G +  29*B) >> 8
//   Cb = (-43*R -  85*G + 128*B + 32768) >> 8
//   Cr = (128*R - 107*G -  21*B + 32768) >> 8
//   Input: 8-bit R, G, B
//   Output: 8-bit Y, Cb, Cr
//   Latency: 3 clock cycles
//////////////////////////////////////////////////////////////////////////////////

module rgb2ycbcr (
    input        clk,
    input        rst_n,
    // input video stream
    input        per_frame_vsync,
    input        per_frame_href,
    input        per_frame_clken,
    input [7:0]  per_img_red,
    input [7:0]  per_img_green,
    input [7:0]  per_img_blue,
    // output video stream
    output       post_frame_vsync,
    output       post_frame_href,
    output       post_frame_clken,
    output [7:0] post_img_Y,
    output [7:0] post_img_Cb,
    output [7:0] post_img_Cr
);

    //==========================================================
    // Stage 1: multiply (fixed-point coefficients)
    //==========================================================
    // max = 255*256 = 65280, 16-bit sufficient
    reg [15:0] r_77, g_150, b_29;
    reg [15:0] r_43, g_85, b_128;
    reg [15:0] r_128, g_107, b_21;

    always @(posedge clk) begin
        r_77  <= 8'd77  * per_img_red;
        g_150 <= 8'd150 * per_img_green;
        b_29  <= 8'd29  * per_img_blue;

        r_43  <= 8'd43  * per_img_red;
        g_85  <= 8'd85  * per_img_green;
        b_128 <= 8'd128 * per_img_blue;

        r_128 <= 8'd128 * per_img_red;
        g_107 <= 8'd107 * per_img_green;
        b_21  <= 8'd21  * per_img_blue;
    end

    //==========================================================
    // Stage 2: sum
    //==========================================================
    // Y: max = 77*255+150*255+29*255 = 65280, 16-bit
    reg [15:0] y_sum;
    // Cb/Cr: signed sum + 32768 offset → need 17-bit unsigned
    reg [16:0] cb_sum;
    reg [16:0] cr_sum;

    always @(posedge clk) begin
        y_sum  <= r_77 + g_150 + b_29;
        cb_sum <= b_128 - r_43 - g_85 + 17'd32768;
        cr_sum <= r_128 - g_107 - b_21 + 17'd32768;
    end

    //==========================================================
    // Stage 3: shift >> 8 and clamp to [0, 255]
    //==========================================================
    reg [7:0] y_r, cb_r, cr_r;
    reg [2:0] vsync_r, href_r, clken_r;

    assign post_frame_vsync = vsync_r[2];
    assign post_frame_href  = href_r[2];
    assign post_frame_clken = clken_r[2];
    assign post_img_Y       = y_r;
    assign post_img_Cb      = cb_r;
    assign post_img_Cr      = cr_r;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            y_r  <= 8'd0;
            cb_r <= 8'd0;
            cr_r <= 8'd0;
            vsync_r <= 3'd0;
            href_r  <= 3'd0;
            clken_r <= 3'd0;
        end else begin
            y_r  <= y_sum[15:8];
            cb_r <= (cb_sum[16]) ? 8'd0 :              // negative → clamp to 0
                    (cb_sum[15:8] == 8'hFF && cb_sum[7]) ? 8'd255 : cb_sum[15:8];
            cr_r <= (cr_sum[16]) ? 8'd0 :
                    (cr_sum[15:8] == 8'hFF && cr_sum[7]) ? 8'd255 : cr_sum[15:8];

            vsync_r <= {vsync_r[1:0], per_frame_vsync};
            href_r  <= {href_r[1:0],  per_frame_href};
            clken_r <= {clken_r[1:0], per_frame_clken};
        end
    end

endmodule
