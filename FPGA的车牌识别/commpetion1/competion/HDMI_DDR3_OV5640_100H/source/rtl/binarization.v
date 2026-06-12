`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Module: binarization
// Description: Binary threshold on 8-bit input (1 clk latency)
//   output = 1 if per_img_Y > threshold, else 0
//////////////////////////////////////////////////////////////////////////////////

module binarization #(
    parameter BINARY_THRESH = 8'd150   // Cb threshold for blue plate detection
)(
    input        clk,
    input        rst_n,
    input        per_frame_vsync,
    input        per_frame_href,
    input        per_frame_clken,
    input [7:0]  per_img_Y,
    output       post_frame_vsync,
    output       post_frame_href,
    output       post_frame_clken,
    output       post_img_bit
);

    assign post_frame_vsync = vsync_r;
    assign post_frame_href  = href_r;
    assign post_frame_clken = clken_r;
    assign post_img_bit     = post_frame_href ? bit_r : 1'b0;

    reg bit_r;
    reg vsync_r, href_r, clken_r;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            bit_r   <= 1'b0;
            vsync_r <= 1'b0;
            href_r  <= 1'b0;
            clken_r <= 1'b0;
        end else begin
            bit_r   <= (per_img_Y > BINARY_THRESH) ? 1'b1 : 1'b0;
            vsync_r <= per_frame_vsync;
            href_r  <= per_frame_href;
            clken_r <= per_frame_clken;
        end
    end

endmodule
