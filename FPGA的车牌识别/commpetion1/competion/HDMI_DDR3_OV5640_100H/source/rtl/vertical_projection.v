`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Module: vertical_projection
// Description:
//   Counts white pixels per image column during active href. A vsync rising edge
//   starts scanning and clearing the previous frame's counters. The longest
//   continuous run of columns over threshold is reported as the plate boundary.
//////////////////////////////////////////////////////////////////////////////////

module vertical_projection #(
    parameter H_NUM       = 11'd1280,
    parameter V_NUM       = 10'd720,
    parameter PROJ_THRESH = 11'd30
)(
    input         clk,
    input         rst_n,

    input         per_frame_vsync,
    input         per_frame_href,
    input         per_frame_clken,
    input         per_img_bit,

    output [10:0] max_line_left,
    output [10:0] max_line_right,
    output        plate_exist
);

    reg vsync_d;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n)
            vsync_d <= 1'b0;
        else
            vsync_d <= per_frame_vsync;
    end

    wire frame_start = per_frame_vsync & ~vsync_d;

    reg [10:0] col_cnt;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n)
            col_cnt <= 11'd0;
        else if (!per_frame_href)
            col_cnt <= 11'd0;
        else if (per_frame_clken && (col_cnt < H_NUM - 1'b1))
            col_cnt <= col_cnt + 1'b1;
    end

    reg [10:0] col_sum [0:2047];

    reg        scanning;
    reg [10:0] scan_cnt;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            scanning <= 1'b0;
            scan_cnt <= 11'd0;
        end else if (frame_start) begin
            scanning <= 1'b1;
            scan_cnt <= 11'd0;
        end else if (scanning) begin
            if (scan_cnt == H_NUM - 1'b1)
                scanning <= 1'b0;
            else
                scan_cnt <= scan_cnt + 1'b1;
        end
    end

    reg [10:0] max_line_left_r;
    reg [10:0] max_line_right_r;
    reg        plate_exist_r;
    reg [10:0] best_line_left;
    reg [10:0] best_line_right;
    reg [10:0] best_len;
    reg [10:0] run_line_left;
    reg [10:0] run_line_right;
    reg [10:0] run_len;
    reg        run_active;

    assign max_line_left  = max_line_left_r;
    assign max_line_right = max_line_right_r;
    assign plate_exist    = plate_exist_r;

    wire col_valid = (col_sum[scan_cnt] > PROJ_THRESH);

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            max_line_left_r  <= 11'd0;
            max_line_right_r <= 11'd0;
            plate_exist_r    <= 1'b0;
            best_line_left   <= 11'd0;
            best_line_right  <= 11'd0;
            best_len         <= 11'd0;
            run_line_left    <= 11'd0;
            run_line_right   <= 11'd0;
            run_len          <= 11'd0;
            run_active       <= 1'b0;
        end else if (frame_start) begin
            max_line_left_r  <= 11'd0;
            max_line_right_r <= 11'd0;
            plate_exist_r    <= 1'b0;
            best_line_left   <= 11'd0;
            best_line_right  <= 11'd0;
            best_len         <= 11'd0;
            run_line_left    <= 11'd0;
            run_line_right   <= 11'd0;
            run_len          <= 11'd0;
            run_active       <= 1'b0;
        end else if (scanning) begin
            if (col_valid) begin
                if (!run_active) begin
                    run_line_left  <= scan_cnt;
                    run_line_right <= scan_cnt;
                    run_len        <= 11'd1;
                    run_active     <= 1'b1;
                end else begin
                    run_line_right <= scan_cnt;
                    run_len        <= run_len + 1'b1;
                end
            end else if (run_active) begin
                if (run_len > best_len) begin
                    best_line_left  <= run_line_left;
                    best_line_right <= run_line_right;
                    best_len        <= run_len;
                end
                run_len    <= 11'd0;
                run_active <= 1'b0;
            end

            if (scan_cnt == H_NUM - 1'b1) begin
                if (run_active && (run_len > best_len)) begin
                    max_line_left_r  <= run_line_left;
                    max_line_right_r <= run_line_right;
                    plate_exist_r    <= 1'b1;
                end else begin
                    max_line_left_r  <= best_line_left;
                    max_line_right_r <= best_line_right;
                    plate_exist_r    <= (best_len != 11'd0);
                end
            end
        end
    end

    always @(posedge clk) begin
        if (scanning) begin
            col_sum[scan_cnt] <= 11'd0;
        end else if (per_frame_href && per_frame_clken) begin
            if (per_img_bit)
                col_sum[col_cnt] <= col_sum[col_cnt] + 1'b1;
        end
    end

endmodule
