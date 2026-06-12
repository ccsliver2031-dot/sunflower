`timescale 1ns / 1ps

module lpr_roi_capture (
    input  wire        clk,
    input  wire        rst_n,

    // 视频流输入 (来自形态学腐蚀后的 1-bit 边缘)
    input  wire        per_frame_vsync,
    input  wire        per_frame_href,
    input  wire        per_frame_clken,
    input  wire        per_img_bit,

    // BRAM 写端口 (Port A)
    output reg         bram_wr_en,
    output reg  [12:0] bram_wr_addr,
    output reg  [7:0]  bram_wr_data,

    // 软核中断信号
    output reg         riscv_interrupt,

    // 调试输出：当前锁定的坐标框
    output reg  [11:0] out_x_min,
    output reg  [11:0] out_x_max,
    output reg  [11:0] out_y_min,
    output reg  [11:0] out_y_max
);

    parameter ROW_WHITE_TH = 12'd30; // 一行中白点超过 30 个才认为是车牌有效行

    // 视频流坐标计数器
    reg [11:0] x_cnt;
    reg [11:0] y_cnt;
    reg        href_d0;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            x_cnt <= 12'd0;
            y_cnt <= 12'd0;
            href_d0 <= 1'b0;
        end else begin
            href_d0 <= per_frame_href;
            
            // X 计数
            if (per_frame_href && per_frame_clken)
                x_cnt <= x_cnt + 1'b1;
            else if (!per_frame_href)
                x_cnt <= 12'd0;
                
            // Y 计数
            if (per_frame_vsync)
                y_cnt <= 12'd0;
            else if (href_d0 && !per_frame_href) // href 下降沿代表一行结束
                y_cnt <= y_cnt + 1'b1;
        end
    end

    //========================================================================
    // 第一步：基于投影和密度的车牌坐标框提取 (Bounding Box Extraction)
    //========================================================================
    reg [11:0] row_white_cnt;
    reg [11:0] row_x_min;
    reg [11:0] row_x_max;

    reg [11:0] frame_x_min, frame_x_max;
    reg [11:0] frame_y_min, frame_y_max;
    reg        y_min_found;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            row_white_cnt <= 12'd0;
            row_x_min <= 12'hFFF;
            row_x_max <= 12'd0;
            
            frame_x_min <= 12'hFFF;
            frame_x_max <= 12'd0;
            frame_y_min <= 12'hFFF;
            frame_y_max <= 12'd0;
            y_min_found <= 1'b0;
            
            out_x_min <= 12'd0;
            out_x_max <= 12'd0;
            out_y_min <= 12'd0;
            out_y_max <= 12'd0;
        end else begin
            // 每一帧开始时，把上一帧算好的坐标输出，并清空当前帧的临时统计
            if (per_frame_vsync) begin
                out_x_min <= frame_x_min;
                out_x_max <= frame_x_max;
                out_y_min <= frame_y_min;
                out_y_max <= frame_y_max;
                
                frame_x_min <= 12'hFFF;
                frame_x_max <= 12'd0;
                frame_y_min <= 12'hFFF;
                frame_y_max <= 12'd0;
                y_min_found <= 1'b0;
                
                row_white_cnt <= 12'd0;
                row_x_min <= 12'hFFF;
                row_x_max <= 12'd0;
            end 
            else if (per_frame_href && per_frame_clken) begin
                // 统计当前行的白点
                if (per_img_bit == 1'b1) begin
                    row_white_cnt <= row_white_cnt + 1'b1;
                    if (x_cnt < row_x_min) row_x_min <= x_cnt;
                    if (x_cnt > row_x_max) row_x_max <= x_cnt;
                end
            end
            else if (href_d0 && !per_frame_href) begin // 行结束
                // 如果这一行的白点密度达到阈值，认为是车牌区域
                if (row_white_cnt > ROW_WHITE_TH) begin
                    // 更新 Y 坐标
                    if (!y_min_found) begin
                        frame_y_min <= y_cnt;
                        y_min_found <= 1'b1;
                    end
                    frame_y_max <= y_cnt; // 不断更新，最后一次有效行就是下边界
                    
                    // 更新 X 坐标
                    if (row_x_min < frame_x_min) frame_x_min <= row_x_min;
                    if (row_x_max > frame_x_max) frame_x_max <= row_x_max;
                end
                
                // 清空行统计，准备下一行
                row_white_cnt <= 12'd0;
                row_x_min <= 12'hFFF;
                row_x_max <= 12'd0;
            end
        end
    end

    //========================================================================
    // 第二步：根据上一帧锁定的坐标框，裁剪当前帧并写入 BRAM
    // 将 1-bit 二值化像素，每 8 个像素打包成 1 个 byte 写入 RAM
    //========================================================================
    reg [2:0] bit_cnt;
    reg [7:0] shift_data;

    wire in_roi = (x_cnt >= out_x_min) && (x_cnt <= out_x_max) && 
                  (y_cnt >= out_y_min) && (y_cnt <= out_y_max);

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            bram_wr_en <= 1'b0;
            bram_wr_addr <= 13'h1FFF; // 设为全1，加1后刚好是0
            bram_wr_data <= 8'd0;
            bit_cnt <= 3'd0;
            shift_data <= 8'd0;
            riscv_interrupt <= 1'b0;
        end else begin
            bram_wr_en <= 1'b0; // 默认不写
            
            if (per_frame_vsync) begin
                bram_wr_addr <= 13'h1FFF;
                bit_cnt <= 3'd0;
                shift_data <= 8'd0;
                riscv_interrupt <= 1'b0; // 一帧开始，拉低中断
            end 
            else if (per_frame_href && per_frame_clken) begin
                if (in_roi && out_y_max > 0) begin // 确保坐标框有效
                    // 把 1-bit 像素移入寄存器
                    shift_data <= {shift_data[6:0], per_img_bit};
                    bit_cnt <= bit_cnt + 1'b1;
                    
                    // 每攒够 8 个像素，写入一次 RAM
                    if (bit_cnt == 3'd7) begin
                        if (bram_wr_addr < 13'd8191) begin // 防止写溢出
                            bram_wr_addr <= bram_wr_addr + 1'b1;
                            bram_wr_data <= {shift_data[6:0], per_img_bit};
                            bram_wr_en <= 1'b1;
                        end
                    end
                end
            end
            
            // 扫描越过车牌下边界时，意味着裁剪完成，触发中断给 RISC-V
            if (href_d0 && !per_frame_href) begin
                if (y_cnt == out_y_max && out_y_max > 0) begin
                    riscv_interrupt <= 1'b1;
                end
            end
        end
    end

endmodule
