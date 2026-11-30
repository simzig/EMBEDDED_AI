`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Company: 
// Engineer: 
// 
// Create Date: 30.11.2026 14:49:01
// Design Name: 
// Module Name: mac_float_tb
// Project Name: 
// Target Devices: 
// Tool Versions: 
// Description: 
// 
// Dependencies: 
// 
// Revision:
// Revision 0.01 - File Created
// Additional Comments:
// 
//////////////////////////////////////////////////////////////////////////////////


module mac_float_tb();

    logic        clock_s;
    logic        resetb_s;
    logic        clear_s;
    logic        start_s;
    logic [31:0] x_s;
    logic [31:0] w_s;
    logic [31:0] acc_s;
    logic        end_s;

    mac_float DUT (
        .clock_i  (clock_s),
        .resetb_i (resetb_s),
        .clear_i  (clear_s),
        .start_i  (start_s),
        .x_i      (x_s),
        .w_i      (w_s),
        .acc_o    (acc_s),
        .end_o    (end_s)
    );

    initial clock_s = 1'b0;
    always #5 clock_s = ~clock_s;

    initial begin
        resetb_s = 1'b0;
        clear_s  = 1'b0;
        start_s  = 1'b0;
        x_s      = 32'd0;
        w_s      = 32'd0;
        #30;
        resetb_s = 1'b1;
        #20;

        // neurone 1 : 1.0x2.0 + 3.0x0.5 + (-1.5)x2.0
        clear_s = 1'b1; #10; clear_s = 1'b0;
        #10;

        // acc = 2.0
        x_s = 32'h3F800000; w_s = 32'h40000000;
        start_s = 1'b1; #10; start_s = 1'b0;
        #300;

        // acc = 3.5
        x_s = 32'h40400000; w_s = 32'h3F000000;
        start_s = 1'b1; #10; start_s = 1'b0;
        #300;

        // acc = 0.5
        x_s = 32'hBFC00000; w_s = 32'h40000000;
        start_s = 1'b1; #10; start_s = 1'b0;
        #300;

        // neurone 2 : 0.1x0.2 + 0.3x0.4 + 0.5x(-0.6) + 0.7x0.8
        clear_s = 1'b1; #10; clear_s = 1'b0;
        #10;

        // acc = 0.02 (3CA3D70B)
        x_s = 32'h3DCCCCCD; w_s = 32'h3E4CCCCD;
        start_s = 1'b1; #10; start_s = 1'b0;
        #300;

        // acc = 0.14 (3E0F5C29)
        x_s = 32'h3E99999A; w_s = 32'h3ECCCCCD;
        start_s = 1'b1; #10; start_s = 1'b0;
        #300;

        // acc = -0.16 (BE23D70B)
        x_s = 32'h3F000000; w_s = 32'hBF19999A;
        start_s = 1'b1; #10; start_s = 1'b0;
        #300;

        // acc = 0.4 (3ECCCCCC)
        x_s = 32'h3F333333; w_s = 32'h3F4CCCCD;
        start_s = 1'b1; #10; start_s = 1'b0;
        #300;
    end

endmodule