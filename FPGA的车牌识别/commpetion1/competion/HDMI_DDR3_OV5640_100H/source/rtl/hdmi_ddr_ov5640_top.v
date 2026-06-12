`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Company:Meyesemi 
// Engineer: Will
// 
// Create Date: 2023-03-17  
// Design Name:  
// Module Name: 
// Project Name: 
// Target Devices: Pango
// Tool Versions: 
// Description: 
//      
// Dependencies: 
// 
// Revision:
// Revision 1.0 - File Created
// Additional Comments:
// 
//////////////////////////////////////////////////////////////////////////////////
`define UD #1
//cmos1、cmos2二选一，作为视频源输入
//`define CMOS_1      //cmos1作为视频输入�?`define CMOS_2      //cmos2作为视频输入�?
module hdmi_ddr_ov5640_top#(
	parameter MEM_ROW_ADDR_WIDTH   = 15         ,
	parameter MEM_COL_ADDR_WIDTH   = 10         ,
	parameter MEM_BADDR_WIDTH      = 3          ,
	parameter MEM_DQ_WIDTH         =  32        ,
	parameter MEM_DQS_WIDTH        =  32/8
)(
	input                                sys_clk              ,//50Mhz
    input                                sys_rst_n            ,//Hardware Reset
    input                                clk_p ,
    input                                clk_n ,
//OV5640
    output  [1:0]                        cmos_init_done       ,//OV5640寄存器初始化完成
    //coms1	
    inout                                cmos1_scl            ,//cmos1 i2c 
    inout                                cmos1_sda            ,//cmos1 i2c 
    input                                cmos1_vsync          ,//cmos1 vsync
    input                                cmos1_href           ,//cmos1 hsync refrence,data valid
    input                                cmos1_pclk           ,//cmos1 pxiel clock
    input   [7:0]                        cmos1_data           ,//cmos1 data
    output                               cmos1_reset          ,//cmos1 reset
    //coms2
    inout                                cmos2_scl            ,//cmos2 i2c 
    inout                                cmos2_sda            ,//cmos2 i2c 
    input                                cmos2_vsync          ,//cmos2 vsync
    input                                cmos2_href           ,//cmos2 hsync refrence,data valid
    input                                cmos2_pclk           ,//cmos2 pxiel clock
    input   [7:0]                        cmos2_data           ,//cmos2 data
    output                               cmos2_reset          ,//cmos2 reset
//DDR
    output                               mem_rst_n                 ,
    output                               mem_ck                    ,
    output                               mem_ck_n                  ,
    output                               mem_cke                   ,
    output                               mem_cs_n                  ,
    output                               mem_ras_n                 ,
    output                               mem_cas_n                 ,
    output                               mem_we_n                  ,
    output                               mem_odt                   ,
    output      [MEM_ROW_ADDR_WIDTH-1:0] mem_a                     ,
    output      [MEM_BADDR_WIDTH-1:0]    mem_ba                    ,
    inout       [MEM_DQ_WIDTH/8-1:0]     mem_dqs                   ,
    inout       [MEM_DQ_WIDTH/8-1:0]     mem_dqs_n                 ,
    inout       [MEM_DQ_WIDTH-1:0]       mem_dq                    ,
    output      [MEM_DQ_WIDTH/8-1:0]     mem_dm                    ,
    output reg                           heart_beat_led            ,
    output                               ddr_init_done             ,
//MS72xx       
    output                               rstn_out                  ,
    output                               iic_tx_scl                ,
    inout                                iic_tx_sda                ,
    output                               hdmi_int_led              ,//HDMI_OUT init done
    output                               led7_done                 ,
    output                               pix_clk                   ,//pixclk                           
    output     reg                       vs_out                    , 
    output     reg                       hs_out                    , 
    output     reg                       de_out                    ,
    output     reg[7:0]                  r_out                     , 
    output     reg[7:0]                  g_out                     , 
    output     reg[7:0]                  b_out         
);
/////////////////////////////////////////////////////////////////////////////////////
// ENABLE_DDR
    parameter CTRL_ADDR_WIDTH = MEM_ROW_ADDR_WIDTH + MEM_BADDR_WIDTH + MEM_COL_ADDR_WIDTH;//28
    parameter TH_1S = 27'd33000000;
/////////////////////////////////////////////////////////////////////////////////////
    reg  [23:0]                 rstn_1ms            ;
    wire                        cmos_scl            ;//cmos i2c clock
    wire                        cmos_sda            ;//cmos i2c data
    wire                        cmos_vsync          ;//cmos vsync
    wire                        cmos_href           ;//cmos hsync refrence,data valid
    wire                        cmos_pclk           ;//cmos pxiel clock
    wire   [7:0]                cmos_data           ;//cmos data
    wire                        cmos_reset          ;//cmos reset
    wire                        initial_en          ;
    wire[15:0]                  cmos1_d_16bit       ;
    wire                        cmos1_href_16bit    ;
    reg [7:0]                   cmos1_d_d0          ;
    reg                         cmos1_href_d0       ;
    reg                         cmos1_vsync_d0      ;
    wire                        cmos1_pclk_16bit    ;
    wire[15:0]                  cmos2_d_16bit       /*synthesis PAP_MARK_DEBUG="1"*/;
    wire                        cmos2_href_16bit    /*synthesis PAP_MARK_DEBUG="1"*/;
    reg [7:0]                   cmos2_d_d0          /*synthesis PAP_MARK_DEBUG="1"*/;
    reg                         cmos2_href_d0       /*synthesis PAP_MARK_DEBUG="1"*/;
    reg                         cmos2_vsync_d0      /*synthesis PAP_MARK_DEBUG="1"*/;
    wire                        cmos2_pclk_16bit    /*synthesis PAP_MARK_DEBUG="1"*/;
    wire[15:0]                  o_rgb565            ;
    wire                        pclk_in_test        ;    
    wire                        vs_in_test          ;
    wire                        de_in_test          ;
    wire[15:0]                  i_rgb565   /*synthesis PAP_MARK_DEBUG="1"*/         ;
    wire                        de_re               ;
    wire                        vs_o                ;
    wire                        hs_o                ;
    wire                        de_o                ;
    wire [11:0]                 hdmi_x              ;
    wire [11:0]                 hdmi_y              ;
//axi bus   
    wire [CTRL_ADDR_WIDTH-1:0]  axi_awaddr                 ;
    wire                        axi_awuser_ap              ;
    wire [3:0]                  axi_awuser_id              ;
    wire [3:0]                  axi_awlen                  ;
    wire                        axi_awready                ;/*synthesis PAP_MARK_DEBUG="1"*/
    wire                        axi_awvalid                ;/*synthesis PAP_MARK_DEBUG="1"*/
    wire [MEM_DQ_WIDTH*8-1:0]   axi_wdata                  ;
    wire [MEM_DQ_WIDTH*8/8-1:0] axi_wstrb                  ;
    wire                        axi_wready                 ;/*synthesis PAP_MARK_DEBUG="1"*/
    wire [3:0]                  axi_wusero_id              ;
    wire                        axi_wusero_last            ;
    wire [CTRL_ADDR_WIDTH-1:0]  axi_araddr                 ;
    wire                        axi_aruser_ap              ;
    wire [3:0]                  axi_aruser_id              ;
    wire [3:0]                  axi_arlen                  ;
    wire                        axi_arready                ;/*synthesis PAP_MARK_DEBUG="1"*/
    wire                        axi_arvalid                ;/*synthesis PAP_MARK_DEBUG="1"*/
    wire [MEM_DQ_WIDTH*8-1:0]   axi_rdata                   /* synthesis syn_keep = 1 */;
    wire                        axi_rvalid                  /* synthesis syn_keep = 1 */;
    wire [3:0]                  axi_rid                    ;
    wire                        axi_rlast                  ;
    reg  [26:0]                 cnt                        ;
    reg  [15:0]                 cnt_1                      ;
/////////////////////////////////////////////////////////////////////////////////////
//PLL

    pll u_pll (
        .clkin1   (  sys_clk    ),//27MHz input
        .clkout0  (  pix_clk    ),//74.25M 720P60
        .clkout1  (  cfg_clk    ),//10MHz
        .clkout2  (  clk_25M    ),//25M
        .lock     (  locked     )
    );

//配置7210
wire init_over_tx;
    ms72xx_ctl ms72xx_ctl(
        .clk             (  cfg_clk        ), //input       clk,
        .rst_n           (  rstn_out       ), //input       rstn,
        .init_over    (  init_over_tx   ), //output      init_over,                                
        .init_over_rx    (  init_over_rx   ), //output      init_over,
//        .iic_tx_scl      (  iic_tx_scl     ), //output      iic_scl,
//        .iic_tx_sda      (  iic_tx_sda     ), //inout       iic_sda
        .iic_scl         (  iic_tx_scl        ), //output      iic_scl,
        .iic_sda         (  iic_tx_sda        )  //inout       iic_sda
    );
//   assign    hdmi_int_led    =    init_over_tx; 
    
    // 延时计数�? �?0MHz cfg_clk�? 0x4C4B40 = 5,000,000 = 500ms
    // 这给DDR3足够时间完成校准, 然后再让MS7210开始I2C初始�?
    always @(posedge cfg_clk or negedge sys_rst_n)
    begin
    	if(!sys_rst_n || !locked)
    	    rstn_1ms <= 24'd0;
    	else
    	begin
    		if(rstn_1ms == 24'h4C4B40)
    		    rstn_1ms <= rstn_1ms;
    		else
    		    rstn_1ms <= rstn_1ms + 1'b1;
    	end
    end
    
    assign rstn_out = (rstn_1ms == 24'h4C4B40);

//配置CMOS///////////////////////////////////////////////////////////////////////////////////
//OV5640 register configure enable    
    power_on_delay	power_on_delay_inst(
    	.clk_50M                 (sys_clk        ),//input
    	.reset_n                 (sys_rst_n      ),//input - 按键复位时摄像头也要重新初始�?    	.camera1_rstn            (cmos1_reset    ),//output
    	.camera2_rstn            (cmos2_reset    ),//output	
    	.camera_pwnd             (               ),//output
    	.initial_en              (initial_en     ) //output		
    );
//CMOS1 Camera 
    reg_config	coms1_reg_config(
    	.clk_25M                 (clk_25M            ),//input
    	.camera_rstn             (cmos1_reset        ),//input
    	.initial_en              (initial_en         ),//input		
    	.i2c_sclk                (cmos1_scl          ),//output
    	.i2c_sdat                (cmos1_sda          ),//inout
    	.reg_conf_done           (cmos_init_done[0]  ),//output config_finished
    	.reg_index               (                   ),//output reg [8:0]
    	.clock_20k               (                   ) //output reg
    );

//CMOS2 Camera 
    reg_config	coms2_reg_config(
    	.clk_25M                 (clk_25M            ),//input
    	.camera_rstn             (cmos2_reset        ),//input
    	.initial_en              (initial_en         ),//input		
    	.i2c_sclk                (cmos2_scl          ),//output
    	.i2c_sdat                (cmos2_sda          ),//inout
    	.reg_conf_done           (cmos_init_done[1]  ),//output config_finished
    	.reg_index               (                   ),//output reg [8:0]
    	.clock_20k               (                   ) //output reg
    );
//CMOS 8bit�?6bit///////////////////////////////////////////////////////////////////////////////////
//CMOS1
    always@(posedge cmos1_pclk)
        begin
            cmos1_d_d0        <= cmos1_data    ;
            cmos1_href_d0     <= cmos1_href    ;
            cmos1_vsync_d0    <= cmos1_vsync   ;
        end

    cmos_8_16bit cmos1_8_16bit(
    	.pclk           (cmos1_pclk       ),//input
    	.rst_n          (cmos_init_done[0]),//input
    	.pdata_i        (cmos1_d_d0       ),//input[7:0]
    	.de_i           (cmos1_href_d0    ),//input
    	.vs_i           (cmos1_vsync_d0    ),//input
    	
    	.pixel_clk      (cmos1_pclk_16bit ),//output
    	.pdata_o        (cmos1_d_16bit    ),//output[15:0]
    	.de_o           (cmos1_href_16bit ) //output
    );
//CMOS2
    always@(posedge cmos2_pclk)
        begin
            cmos2_d_d0        <= cmos2_data    ;
            cmos2_href_d0     <= cmos2_href    ;
            cmos2_vsync_d0    <= cmos2_vsync   ;
        end

    cmos_8_16bit cmos2_8_16bit(
    	.pclk           (cmos2_pclk       ),//input
    	.rst_n          (cmos_init_done[1]),//input
    	.pdata_i        (cmos2_d_d0       ),//input[7:0]
    	.de_i           (cmos2_href_d0    ),//input
    	.vs_i           (cmos2_vsync_d0    ),//input
    	
    	.pixel_clk      (cmos2_pclk_16bit ),//output
    	.pdata_o        (cmos2_d_16bit    ),//output[15:0]
    	.de_o           (cmos2_href_16bit ) //output
    );
//输入视频源选择//////////////////////////////////////////////////////////////////////////////////////////
`ifdef CMOS_1
assign     pclk_in_test    =    cmos1_pclk_16bit    ;
assign     vs_in_test      =    cmos1_vsync_d0      ;
assign     de_in_test      =    cmos1_href_16bit    ;
assign     i_rgb565        =    {cmos1_d_16bit[4:0],cmos1_d_16bit[10:5],cmos1_d_16bit[15:11]};//{r,g,b}
`elsif CMOS_2
assign     pclk_in_test    =    cmos2_pclk_16bit    ;
assign     vs_in_test      =    cmos2_vsync_d0      ;
assign     de_in_test      =    cmos2_href_16bit    ;
assign     i_rgb565        =    {cmos2_d_16bit[4:0],cmos2_d_16bit[10:5],cmos2_d_16bit[15:11]};//{r,g,b}
`endif
 assign    hdmi_int_led    = |i_rgb565;

//////////////////////////////////////////////////////////////////////////////////////////////////////////
// 灰度化模�? RGB565 -> Gray (1 clk latency)
    wire [15:0] gray_rgb565;
    wire [7:0]  gray_y8;
    wire        gray_vsync;
    wire        gray_href;
    wire        gray_clken;

    rgb565_to_gray u_rgb565_to_gray (
        .pclk              (  pclk_in_test     ),
        .rst_n             (  ddr_init_done    ),
        .per_frame_vsync   (  vs_in_test       ),
        .per_frame_href    (  de_in_test       ),
        .per_frame_clken   (  de_in_test       ),
        .per_img_rgb565    (  i_rgb565         ),
        .post_frame_vsync  (  gray_vsync       ),
        .post_frame_href   (  gray_href        ),
        .post_frame_clken  (  gray_clken       ),
        .post_img_gray     (  gray_rgb565      ),
        .post_img_y        (  gray_y8          )
    );

//////////////////////////////////////////////////////////////////////////////////////////////////////////
// Sobel 边缘检�? 8-bit灰度 -> 1-bit边缘�?
    wire        sobel_vsync;
    wire        sobel_href;
    wire        sobel_clken;
    wire        sobel_bit;

    sobel_edge_detector #(
        .SOBEL_THRESHOLD    (  120              )  // 阈�? 上板后可�?
    ) u_sobel (
        .clk                (  pclk_in_test     ),
        .rst_n              (  ddr_init_done    ),
        .per_frame_vsync    (  gray_vsync       ),
        .per_frame_href     (  gray_href        ),
        .per_frame_clken    (  gray_clken       ),
        .per_img_y          (  gray_y8          ),
        .post_frame_vsync   (  sobel_vsync      ),
        .post_frame_href    (  sobel_href       ),
        .post_frame_clken   (  sobel_clken      ),
        .post_img_bit       (  sobel_bit        )
    );

    //==========================================================
    // 颜色二值化: RGB565 �?RGB888 �?YCbCr �?Cb阈值过�?    //   Sobel延迟7clk, 颜色链路延迟4clk, �?clk需对齐
    //==========================================================

    // RGB565 �?RGB888 (registered, 1 clk)
    reg [7:0]  r888, g888, b888;
    reg        rgb_vsync, rgb_href, rgb_clken;

    always @(posedge pclk_in_test) begin
        r888    <= {i_rgb565[15:11], i_rgb565[14:12]};
        g888    <= {i_rgb565[10:5],  i_rgb565[9:8]};
        b888    <= {i_rgb565[4:0],   i_rgb565[4:2]};
        rgb_vsync <= vs_in_test;
        rgb_href  <= de_in_test;
        rgb_clken <= de_in_test;
    end

    // RGB888 �?YCbCr (3 clk latency)
    wire        ycbcr_vsync, ycbcr_href, ycbcr_clken;
    wire [7:0]  y_out, cb_out, cr_out;

    rgb2ycbcr u_rgb2ycbcr (
        .clk                (  pclk_in_test     ),
        .rst_n              (  ddr_init_done    ),
        .per_frame_vsync    (  rgb_vsync        ),
        .per_frame_href     (  rgb_href         ),
        .per_frame_clken    (  rgb_clken        ),
        .per_img_red        (  r888             ),
        .per_img_green      (  g888             ),
        .per_img_blue       (  b888             ),
        .post_frame_vsync   (  ycbcr_vsync      ),
        .post_frame_href    (  ycbcr_href       ),
        .post_frame_clken   (  ycbcr_clken      ),
        .post_img_Y         (  y_out            ),
        .post_img_Cb        (  cb_out           ),
        .post_img_Cr        (  cr_out           )
    );

    // Cb 二值化 (1 clk latency, 总延�?clk)
    wire        blue_vsync, blue_href, blue_clken, blue_bit;

    binarization #(
        .BINARY_THRESH      (  8'd150           )  // Cb阈�? 上板后可�?
    ) u_binarize_cb (
        .clk                (  pclk_in_test     ),
        .rst_n              (  ddr_init_done    ),
        .per_frame_vsync    (  ycbcr_vsync      ),
        .per_frame_href     (  ycbcr_href       ),
        .per_frame_clken    (  ycbcr_clken      ),
        .per_img_Y          (  cb_out           ),
        .post_frame_vsync   (  blue_vsync       ),
        .post_frame_href    (  blue_href        ),
        .post_frame_clken   (  blue_clken       ),
        .post_img_bit       (  blue_bit         )
    );

    // 对齐延迟: 颜色链路比Sobel�?�? �?拍寄存器
    reg [2:0] mask_dly;
    reg [2:0] mask_vsync_d, mask_href_d, mask_clken_d;

    always @(posedge pclk_in_test or negedge ddr_init_done) begin
        if (!ddr_init_done) begin
            mask_dly      <= 3'd0;
            mask_vsync_d  <= 3'd0;
            mask_href_d   <= 3'd0;
            mask_clken_d  <= 3'd0;
        end else begin
            mask_dly      <= {mask_dly[1:0], blue_bit};
            mask_vsync_d  <= {mask_vsync_d[1:0], blue_vsync};
            mask_href_d   <= {mask_href_d[1:0],  blue_href};
            mask_clken_d  <= {mask_clken_d[1:0], blue_clken};
        end
    end

    // Sobel AND 蓝色掩码: 只保留蓝色区域内的边�?    wire        masked_bit   = sobel_bit & mask_dly[2];
    wire        masked_vsync = sobel_vsync;
    wire        masked_href  = sobel_href;
    wire        masked_clken = sobel_clken;

    //==========================================================
    // 形态学处理: 膨胀 (Dilation) -> 让线条变粗连成色�?    //==========================================================
    wire        dilate_vsync;
    wire        dilate_href;
    wire        dilate_clken;
    wire        dilate_bit;

    morph_dilate u_dilate(
        .clk                (  pclk_in_test     ),
        .rst_n              (  ddr_init_done    ),
        .per_frame_vsync    (  masked_vsync     ),
        .per_frame_href     (  masked_href      ),
        .per_frame_clken    (  masked_clken     ),
        .per_img_bit        (  masked_bit       ),
        .post_frame_vsync   (  dilate_vsync     ),
        .post_frame_href    (  dilate_href      ),
        .post_frame_clken   (  dilate_clken     ),
        .post_img_bit       (  dilate_bit       )
    );

    //==========================================================
    // 形态学处理: 腐蚀 (Erosion) -> 去除孤立的噪点块
    //==========================================================
    wire        erode_vsync;
    wire        erode_href;
    wire        erode_clken;
    wire        erode_bit;

    morph_erode u_erode(
        .clk                (  pclk_in_test     ),
        .rst_n              (  ddr_init_done    ),
        .per_frame_vsync    (  dilate_vsync     ),
        .per_frame_href     (  dilate_href      ),
        .per_frame_clken    (  dilate_clken     ),
        .per_img_bit        (  dilate_bit       ),
        .post_frame_vsync   (  erode_vsync      ),
        .post_frame_href    (  erode_href       ),
        .post_frame_clken   (  erode_clken      ),
        .post_img_bit       (  erode_bit        )
    );

    //==========================================================
    // 水平投影: 统计每行白点�? 定位车牌垂直边界
    //==========================================================
    wire [9:0]  proj_line_up;
    wire [9:0]  proj_line_down;
    wire        proj_plate_exist;

    horizon_projection #(
        .H_NUM          (  11'd1280         ),
        .V_NUM          (  10'd720          ),
        .PROJ_THRESH    (  10'd60           )  // Blue pixels per row, tune on board
    ) u_horizon_proj (
        .clk                (  pclk_in_test     ),
        .rst_n              (  ddr_init_done    ),
        .per_frame_vsync    (  blue_vsync       ),
        .per_frame_href     (  blue_href        ),
        .per_frame_clken    (  blue_clken       ),
        .per_img_bit        (  blue_bit         ),
        .max_line_up        (  proj_line_up     ),
        .max_line_down      (  proj_line_down   ),
        .plate_exist        (  proj_plate_exist )
    );

    reg        blue_vsync_d;
    reg        blue_href_d;
    reg [9:0]  blue_y_cnt;

    always @(posedge pclk_in_test or negedge ddr_init_done) begin
        if (!ddr_init_done) begin
            blue_vsync_d <= 1'b0;
            blue_href_d  <= 1'b0;
            blue_y_cnt   <= 10'd0;
        end else begin
            blue_vsync_d <= blue_vsync;
            blue_href_d  <= blue_href;

            if (blue_vsync & ~blue_vsync_d)
                blue_y_cnt <= 10'd0;
            else if (blue_href_d & ~blue_href && (blue_y_cnt < 10'd719))
                blue_y_cnt <= blue_y_cnt + 1'b1;
        end
    end

    wire [9:0] proj_line_up_pad   = (proj_line_up > 10'd8) ? (proj_line_up - 10'd8) : 10'd0;
    wire [9:0] proj_line_down_pad = (proj_line_down < 10'd711) ? (proj_line_down + 10'd8) : 10'd719;
    wire       blue_y_in_plate    = proj_plate_exist &&
                                    (blue_y_cnt >= proj_line_up_pad) &&
                                    (blue_y_cnt <= proj_line_down_pad);
    wire       blue_roi_bit       = blue_bit & blue_y_in_plate;

    //==========================================================
    // 垂直投影: 统计每列白点�? 定位车牌水平边界
    //==========================================================
    wire [10:0] proj_line_left;
    wire [10:0] proj_line_right;
    wire        proj_plate_exist_v;

    vertical_projection #(
        .H_NUM          (  11'd1280         ),
        .V_NUM          (  10'd720          ),
        .PROJ_THRESH    (  11'd10           )  // Blue pixels per column, tune on board
    ) u_vert_proj (
        .clk                (  pclk_in_test     ),
        .rst_n              (  ddr_init_done    ),
        .per_frame_vsync    (  blue_vsync       ),
        .per_frame_href     (  blue_href        ),
        .per_frame_clken    (  blue_clken       ),
        .per_img_bit        (  blue_roi_bit     ),
        .max_line_left      (  proj_line_left   ),
        .max_line_right     (  proj_line_right  ),
        .plate_exist        (  proj_plate_exist_v )
    );

    // 临时显示: 原图形态学结果 (后续替换为裁�?识别)
    wire [15:0] morph_rgb565 = {16{erode_bit}};

    // Plate box candidate from projection results. Coordinates are generated in
    // the camera pixel clock domain and sampled into the HDMI pixel clock domain.
    reg [9:0]  plate_top_d0, plate_top_d1;
    reg [9:0]  plate_bottom_d0, plate_bottom_d1;
    reg [10:0] plate_left_d0, plate_left_d1;
    reg [10:0] plate_right_d0, plate_right_d1;
    reg        plate_valid_d0, plate_valid_d1;

    always @(posedge pix_clk) begin
        plate_top_d0    <= proj_line_up;
        plate_top_d1    <= plate_top_d0;
        plate_bottom_d0 <= proj_line_down;
        plate_bottom_d1 <= plate_bottom_d0;
        plate_left_d0   <= proj_line_left;
        plate_left_d1   <= plate_left_d0;
        plate_right_d0  <= proj_line_right;
        plate_right_d1  <= plate_right_d0;
        plate_valid_d0  <= proj_plate_exist & proj_plate_exist_v;
        plate_valid_d1  <= plate_valid_d0;
    end

    wire [10:0] plate_width  = (plate_right_d1 > plate_left_d1) ?
                               (plate_right_d1 - plate_left_d1) : 11'd0;
    wire [9:0]  plate_height = (plate_bottom_d1 > plate_top_d1) ?
                               (plate_bottom_d1 - plate_top_d1) : 10'd0;

    wire plate_size_valid = plate_valid_d1 &&
                            (plate_width  > 11'd50)  && (plate_width  < 11'd420) &&
                            (plate_height > 10'd12)  && (plate_height < 10'd120) &&
                            (plate_width  > {plate_height, 1'b0}) &&
                            (plate_width  < ({plate_height, 2'b00} + {plate_height, 1'b0}));

    wire [10:0] box_left   = (plate_left_d1 > 11'd4) ? (plate_left_d1 - 11'd4) : 11'd0;
    wire [10:0] box_right  = (plate_right_d1 < 11'd1275) ? (plate_right_d1 + 11'd4) : 11'd1279;
    wire [9:0]  box_top    = (plate_top_d1 > 10'd4) ? (plate_top_d1 - 10'd4) : 10'd0;
    wire [9:0]  box_bottom = (plate_bottom_d1 < 10'd715) ? (plate_bottom_d1 + 10'd4) : 10'd719;

    wire box_x_match = (hdmi_x[10:0] >= box_left) && (hdmi_x[10:0] <= box_right);
    wire box_y_match = (hdmi_y[9:0]  >= box_top)  && (hdmi_y[9:0]  <= box_bottom);
    wire box_vline   = ((hdmi_x[10:0] >= box_left)  && (hdmi_x[10:0] <= box_left  + 11'd2)) ||
                       ((hdmi_x[10:0] <= box_right) && (hdmi_x[10:0] >= box_right - 11'd2));
    wire box_hline   = ((hdmi_y[9:0]  >= box_top)   && (hdmi_y[9:0]  <= box_top   + 10'd2)) ||
                       ((hdmi_y[9:0]  <= box_bottom)&& (hdmi_y[9:0]  >= box_bottom- 10'd2));
    wire plate_box_on = de_o && plate_size_valid &&
                        ((box_x_match && box_hline) || (box_y_match && box_vline));

    assign led7_done = plate_size_valid;

//////////////////////////////////////////////////////////////////////////////////////////////////////////
//修改ddr读写模块v1
    fram_buf fram_buf(
        .ddr_clk        (  core_clk             ),//input                         ddr_clk,
        .ddr_rstn       (  ddr_init_done        ),//input                         ddr_rstn,
        //data_in
        .vin_clk        (  pclk_in_test         ),//input                         vin_clk,
        .wr_fsync       (  erode_vsync          ),//input                         wr_fsync,
        .wr_en          (  erode_clken          ),//input                         wr_en,
        .wr_data        (  morph_rgb565         ),//input  [15 : 0]  wr_data,
        //data_out
        .vout_clk       (  pix_clk              ),//input                         vout_clk,
        .rd_fsync       (  vs_o               ),//input                         rd_fsync,
        .rd_en          (  de_re                ),//input                         rd_en,
        .vout_de        (  de_o               ),//output                        vout_de,
        .vout_data      (  o_rgb565             ),//output [PIX_WIDTH- 1'b1 : 0]  vout_data,
        .init_done      (  init_done            ),//output reg                    init_done,
        //axi bus
        .axi_awaddr     (  axi_awaddr           ),// output[27:0]
        .axi_awid       (  axi_awuser_id        ),// output[3:0]
        .axi_awlen      (  axi_awlen            ),// output[3:0]
        .axi_awsize     (                       ),// output[2:0]
        .axi_awburst    (                       ),// output[1:0]
        .axi_awready    (  axi_awready          ),// input
        .axi_awvalid    (  axi_awvalid          ),// output               
        .axi_wdata      (  axi_wdata            ),// output[255:0]
        .axi_wstrb      (  axi_wstrb            ),// output[31:0]
        .axi_wlast      (  axi_wusero_last      ),// input
        .axi_wvalid     (                       ),// output
        .axi_wready     (  axi_wready           ),// input
        .axi_bid        (  4'd0                 ),// input[3:0]
        .axi_araddr     (  axi_araddr           ),// output[27:0]
        .axi_arid       (  axi_aruser_id        ),// output[3:0]
        .axi_arlen      (  axi_arlen            ),// output[3:0]
        .axi_arsize     (                       ),// output[2:0]
        .axi_arburst    (                       ),// output[1:0]
        .axi_arvalid    (  axi_arvalid          ),// output
        .axi_arready    (  axi_arready          ),// input
        .axi_rready     (                       ),// output
        .axi_rdata      (  axi_rdata            ),// input[255:0]
        .axi_rvalid     (  axi_rvalid           ),// input
        .axi_rlast      (  axi_rlast            ),// input
        .axi_rid        (  axi_rid              ) // input[3:0]         
    );

     always@(posedge pix_clk) begin
        if (plate_box_on) begin
            r_out <= 8'hff;
            g_out <= 8'h00;
            b_out <= 8'h00;
        end else begin
            r_out <= {o_rgb565[15:11],3'b0};
            g_out <= {o_rgb565[10:5],2'b0 };
            b_out <= {o_rgb565[4:0],3'b0  };
        end
        vs_out<=vs_o;
        hs_out<=hs_o;
        de_out<=de_o;
     end
/////////////////////////////////////////////////////////////////////////////////////
// pix_clk domain power-on reset
//   问题: pix_clk �?PLL 锁定后立即输�? �?DDR3 校准需要几�?ms
//         sync_vg 直接�?ddr_init_done 做复�? 上电期间输出不确定时�?//         导致显示器锁定错误信�? DDR3 就绪后也无法恢复
//   修复: �?locked 同步�?pix_clk �?+ 计数�? 确保 pix_clk 稳定后才释放复位
    reg        pix_rstn_meta = 1'b0;
    reg        pix_rstn_sync = 1'b0;
    reg [7:0]  pix_rst_cnt   = 8'd0;
    wire       pix_rstn      = pix_rst_cnt[7];  // 最高位做复位释�?
    always @(posedge pix_clk) begin
        pix_rstn_meta <= locked;
        pix_rstn_sync <= pix_rstn_meta;
    end

    always @(posedge pix_clk) begin
        if (!pix_rstn_sync)
            pix_rst_cnt <= 8'd0;
        else if (!pix_rst_cnt[7])
            pix_rst_cnt <= pix_rst_cnt + 8'd1;
    end

//产生visa时序
     sync_vg sync_vg(
        .clk            (  pix_clk              ),//input                   clk,
        .rstn           (  pix_rstn & ddr_init_done ),//input                rstn,
        .vs_out         (  vs_o                 ),//output reg              vs_out,
        .hs_out         (  hs_o                 ),//output reg              hs_out,
        .de_out         (  de_re                     ),//output reg              de_out,
        .de_re          (                  ),
        .x_act          (  hdmi_x              ),
        .y_act          (  hdmi_y              )
    );  
////////////////////////////////////////////////////////////////////////////////////////////
//ddr    
/*        ddr3_100h ddr3_100h (
             .ref_clk                   (sys_clk            ),
             .resetn                    (rstn_out           ),// input
             .ddr_init_done             (ddr_init_done      ),// output
             .ddrphy_clkin              (core_clk           ),// output
             .pll_lock                  (pll_lock           ),// output

             .axi_awaddr                (axi_awaddr         ),// input [27:0]
             .axi_awuser_ap             (1'b0               ),// input
             .axi_awuser_id             (axi_awuser_id      ),// input [3:0]
             .axi_awlen                 (axi_awlen          ),// input [3:0]
             .axi_awready               (axi_awready        ),// output
             .axi_awvalid               (axi_awvalid        ),// input
             .axi_wdata                 (axi_wdata          ),
             .axi_wstrb                 (axi_wstrb          ),// input [31:0]
             .axi_wready                (axi_wready         ),// output
             .axi_wusero_id             (                   ),// output [3:0]
             .axi_wusero_last           (axi_wusero_last    ),// output
             .axi_araddr                (axi_araddr         ),// input [27:0]
             .axi_aruser_ap             (1'b0               ),// input
             .axi_aruser_id             (axi_aruser_id      ),// input [3:0]
             .axi_arlen                 (axi_arlen          ),// input [3:0]
             .axi_arready               (axi_arready        ),// output
             .axi_arvalid               (axi_arvalid        ),// input
             .axi_rdata                 (axi_rdata          ),// output [255:0]
             .axi_rid                   (axi_rid            ),// output [3:0]
             .axi_rlast                 (axi_rlast          ),// output
             .axi_rvalid                (axi_rvalid         ),// output

             .apb_clk                   (1'b0               ),// input
             .apb_rst_n                 (1'b1               ),// input
             .apb_sel                   (1'b0               ),// input
             .apb_enable                (1'b0               ),// input
             .apb_addr                  (8'b0               ),// input [7:0]
             .apb_write                 (1'b0               ),// input
             .apb_ready                 (                   ), // output
             .apb_wdata                 (16'b0              ),// input [15:0]
             .apb_rdata                 (                   ),// output [15:0]
             .apb_int                   (                   ),// output

             .mem_rst_n                 (mem_rst_n          ),// output
             .mem_ck                    (mem_ck             ),// output
             .mem_ck_n                  (mem_ck_n           ),// output
             .mem_cke                   (mem_cke            ),// output
             .mem_cs_n                  (mem_cs_n           ),// output
             .mem_ras_n                 (mem_ras_n          ),// output
             .mem_cas_n                 (mem_cas_n          ),// output
             .mem_we_n                  (mem_we_n           ),// output
             .mem_odt                   (mem_odt            ),// output
             .mem_a                     (mem_a              ),// output [14:0]
             .mem_ba                    (mem_ba             ),// output [2:0]
             .mem_dqs                   (mem_dqs            ),// inout [3:0]
             .mem_dqs_n                 (mem_dqs_n          ),// inout [3:0]
             .mem_dq                    (mem_dq             ),// inout [31:0]
             .mem_dm                    (mem_dm             ),// output [3:0]
             //debug
             .debug_data                (                   ),// output [135:0]
             .debug_slice_state         (                   ),// output [51:0]
             .debug_calib_ctrl          (                   ),// output [21:0]
             .ck_dly_set_bin            (                   ),// output [7:0]
             .force_ck_dly_en           (1'b0               ),// input
             .force_ck_dly_set_bin      (8'h05              ),// input [7:0]
             .dll_step                  (                   ),// output [7:0]
             .dll_lock                  (                   ),// output
             .init_read_clk_ctrl        (2'b0               ),// input [1:0]
             .init_slip_step            (4'b0               ),// input [3:0]
             .force_read_clk_ctrl       (1'b0               ),// input
             .ddrphy_gate_update_en     (1'b0               ),// input
             .update_com_val_err_flag   (                   ),// output [3:0]
             .rd_fake_stop              (1'b0               ) // input
       );*/
wire clk_125Mhz ;

GTP_INBUFGDS #(
    .IOSTANDARD("DEFAULT"),
    .TERM_DIFF("ON")
) u_gtp (
    .O(clk_125Mhz), // OUTPUT  
    .I(clk_p), // INPUT  
    .IB(clk_n) // INPUT  
);
 ddr3_test u_ddr3_test_h(
             .ref_clk                   (clk_125Mhz            ),
             .resetn                    (rstn_out           ),// input
             .ddr_init_done             (ddr_init_done      ),// output

             .pll_lock                  (pll_lock           ),// output

             .core_clk                  (core_clk),                                  // output

             .phy_pll_lock              (phy_pll_lock),                          // output
             .gpll_lock                 (gpll_lock),                                // output
             .rst_gpll_lock             (rst_gpll_lock),                        // output
             .ddrphy_cpd_lock           (ddrphy_cpd_lock),                    // output
             //.ddr_init_done             (ddr_init_done),                        // output


             .axi_awaddr                (axi_awaddr         ),// input [27:0]
             .axi_awuser_ap             (1'b0               ),// input
             .axi_awuser_id             (axi_awuser_id      ),// input [3:0]
             .axi_awlen                 (axi_awlen          ),// input [3:0]
             .axi_awready               (axi_awready        ),// output
             .axi_awvalid               (axi_awvalid        ),// input
             .axi_wdata                 (axi_wdata          ),
             .axi_wstrb                 (axi_wstrb          ),// input [31:0]
             .axi_wready                (axi_wready         ),// output
             .axi_wusero_id             (                   ),// output [3:0]
             .axi_wusero_last           (axi_wusero_last    ),// output
             .axi_araddr                (axi_araddr         ),// input [27:0]
             .axi_aruser_ap             (1'b0               ),// input
             .axi_aruser_id             (axi_aruser_id      ),// input [3:0]
             .axi_arlen                 (axi_arlen          ),// input [3:0]
             .axi_arready               (axi_arready        ),// output
             .axi_arvalid               (axi_arvalid        ),// input
             .axi_rdata                 (axi_rdata          ),// output [255:0]
             .axi_rid                   (axi_rid            ),// output [3:0]
             .axi_rlast                 (axi_rlast          ),// output
             .axi_rvalid                (axi_rvalid         ),// output

             .apb_clk                   (1'b0               ),// input
             .apb_rst_n                 (1'b1               ),// input
             .apb_sel                   (1'b0               ),// input
             .apb_enable                (1'b0               ),// input
             .apb_addr                  (8'b0               ),// input [7:0]
             .apb_write                 (1'b0               ),// input
             .apb_ready                 (                   ), // output
             .apb_wdata                 (16'b0              ),// input [15:0]
             .apb_rdata                 (                   ),// output [15:0]
//             .apb_int                   (                   ),// output

             .mem_rst_n                 (mem_rst_n          ),// output
             .mem_ck                    (mem_ck             ),// output
             .mem_ck_n                  (mem_ck_n           ),// output
             .mem_cke                   (mem_cke            ),// output
             .mem_cs_n                  (mem_cs_n           ),// output
             .mem_ras_n                 (mem_ras_n          ),// output
             .mem_cas_n                 (mem_cas_n          ),// output
             .mem_we_n                  (mem_we_n           ),// output
             .mem_odt                   (mem_odt            ),// output
             .mem_a                     (mem_a              ),// output [14:0]
             .mem_ba                    (mem_ba             ),// output [2:0]
             .mem_dqs                   (mem_dqs            ),// inout [3:0]
             .mem_dqs_n                 (mem_dqs_n          ),// inout [3:0]
             .mem_dq                    (mem_dq             ),// inout [31:0]
             .mem_dm                    (mem_dm             ),// output [3:0]
             //debug

  .dbg_gate_start(1'b0),                      // input
  .dbg_cpd_start(1'b0),                        // input
  .dbg_ddrphy_rst_n(1'b1),                  // input
  .dbg_gpll_scan_rst(1'b0),                // input
  .samp_position_dyn_adj(1'b0),        // input
  .init_samp_position_even(32'd0),    // input [31:0]
  .init_samp_position_odd(32'd0),      // input [31:0]
  .wrcal_position_dyn_adj(1'b0),      // input
  .init_wrcal_position(32'd0),            // input [31:0]
  .force_read_clk_ctrl(1'b0),            // input
  .init_slip_step(16'd0),                      // input [15:0]
  .init_read_clk_ctrl(12'd0),              // input [11:0]
  .debug_calib_ctrl(),                  // output [33:0]
  .dbg_slice_status(),                  // output [67:0]
  .dbg_slice_state(),                    // output [87:0]
  .debug_data(),                              // output [275:0]
  .dbg_dll_upd_state(),                // output [1:0]
  .debug_gpll_dps_phase(),          // output [8:0]
  .dbg_rst_dps_state(),                // output [2:0]
  .dbg_tran_err_rst_cnt(),          // output [5:0]
  .dbg_ddrphy_init_fail(),          // output
  .debug_cpd_offset_adj(1'b0),          // input
  .debug_cpd_offset_dir(1'b0),          // input
  .debug_cpd_offset(10'd0),                  // input [9:0]
  .debug_dps_cnt_dir0(),              // output [9:0]
  .debug_dps_cnt_dir1(),              // output [9:0]
  .ck_dly_en(1'b0),                                // input
  .init_ck_dly_step(8'h0),                  // input [7:0]
  .ck_dly_set_bin(),                      // output [7:0]
  .align_error(),                            // output
  .debug_rst_state(),                    // output [3:0]
  .debug_cpd_state()                     // output [3:0]
       );
//心跳信号
     always@(posedge core_clk) begin
        if (!ddr_init_done)
            cnt <= 27'd0;
        else if ( cnt >= TH_1S )
            cnt <= 27'd0;
        else
            cnt <= cnt + 27'd1;
     end

     always @(posedge core_clk)
        begin
        if (!ddr_init_done)
            heart_beat_led <= 1'd1;
        else if ( cnt >= TH_1S )
            heart_beat_led <= ~heart_beat_led;
    end
                 
/////////////////////////////////////////////////////////////////////////////////////
endmodule
