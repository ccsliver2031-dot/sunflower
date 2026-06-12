`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Module: horizon_projection
// Description:
//   Counts white pixels per active line and chooses the longest continuous run
//   of valid rows. The selected top/bottom boundaries are published on the next
//   vsync rising edge, so outputs belong to a complete previous frame.
//////////////////////////////////////////////////////////////////////////////////

module horizon_projection #(
    parameter H_NUM       = 11'd1280,
    parameter V_NUM       = 10'd720,
    parameter PROJ_THRESH = 10'd40
)(
    input        clk,
    input        rst_n,

    input        per_frame_vsync,
    input        per_frame_href,
    input        per_frame_clken,
    input        per_img_bit,

    output [9:0] max_line_up,
    output [9:0] max_line_down,
    output       plate_exist
);

    reg vsync_d;
    reg href_d;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            vsync_d <= 1'b0;
            href_d  <= 1'b0;
        end else begin
            vsync_d <= per_frame_vsync;
            href_d  <= per_frame_href;
        end
    end

    wire frame_start = per_frame_vsync & ~vsync_d;
    wire row_end     = href_d & ~per_frame_href;

    reg [9:0]  row_cnt;
    reg [10:0] row_count;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n)
            row_cnt <= 10'd0;
        else if (frame_start)
            row_cnt <= 10'd0;
        else if (row_end && (row_cnt < V_NUM - 1'b1))
            row_cnt <= row_cnt + 1'b1;
    end

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n)
            row_count <= 11'd0;
        else if (!per_frame_href)
            row_count <= 11'd0;
        else if (per_frame_clken && per_img_bit)
            row_count <= row_count + 1'b1;
    end

    reg [9:0] max_line_up_r;
    reg [9:0] max_line_down_r;
    reg       plate_exist_r;
    reg [9:0] best_line_up;
    reg [9:0] best_line_down;
    reg [9:0] best_len;
    reg [9:0] run_line_up;
    reg [9:0] run_line_down;
    reg [9:0] run_len;
    reg       run_active;

    assign max_line_up   = max_line_up_r;
    assign max_line_down = max_line_down_r;
    assign plate_exist   = plate_exist_r;

    wire row_valid = (row_count > {1'b0, PROJ_THRESH});

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            max_line_up_r   <= 10'd0;
            max_line_down_r <= 10'd0;
            plate_exist_r   <= 1'b0;
            best_line_up    <= 10'd0;
            best_line_down  <= 10'd0;
            best_len        <= 10'd0;
            run_line_up     <= 10'd0;
            run_line_down   <= 10'd0;
            run_len         <= 10'd0;
            run_active      <= 1'b0;
        end else if (frame_start) begin
            if (run_active && (run_len > best_len)) begin
                max_line_up_r   <= run_line_up;
                max_line_down_r <= run_line_down;
                plate_exist_r   <= 1'b1;
            end else begin
                max_line_up_r   <= best_line_up;
                max_line_down_r <= best_line_down;
                plate_exist_r   <= (best_len != 10'd0);
            end
            best_line_up    <= 10'd0;
            best_line_down  <= 10'd0;
            best_len        <= 10'd0;
            run_line_up     <= 10'd0;
            run_line_down   <= 10'd0;
            run_len         <= 10'd0;
            run_active      <= 1'b0;
        end else if (row_end) begin
            if (row_valid) begin
                if (!run_active) begin
                    run_line_up   <= row_cnt;
                    run_line_down <= row_cnt;
                    run_len       <= 10'd1;
                    run_active    <= 1'b1;
                end else begin
                    run_line_down <= row_cnt;
                    run_len       <= run_len + 1'b1;
                end
            end else if (run_active) begin
                if (run_len > best_len) begin
                    best_line_up   <= run_line_up;
                    best_line_down <= run_line_down;
                    best_len       <= run_len;
                end
                run_len    <= 10'd0;
                run_active <= 1'b0;
            end
        end
    end

endmodule
