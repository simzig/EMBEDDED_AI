`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Company: 
// Engineer: 
// 
// Create Date: 30.11.2026 14:42:21
// Design Name: 
// Module Name: mac_float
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

module mac_float (
    input  logic        clock_i,
    input  logic        resetb_i,
    input  logic        clear_i,
    input  logic        start_i,
    input  logic [31:0] x_i,
    input  logic [31:0] w_i,
    output logic [31:0] acc_o,
    output logic        end_o
);

    typedef enum logic [1:0] {IDLE, MULT, ADD} state_t;
    state_t state_s;

    logic        mult_start_s;
    logic [31:0] prod_s;
    logic        mult_end_s;
    logic        add_start_s;
    logic [31:0] sum_s;
    logic        sum_valid_s;

    assign mult_start_s = (state_s == IDLE) && start_i;
    assign add_start_s  = (state_s == MULT) && mult_end_s;

    mult_float u_mult (
        .clock_i  (clock_i),
        .resetb_i (resetb_i),
        .start_i  (mult_start_s),
        .a_i      (x_i),
        .b_i      (w_i),
        .result_o (prod_s),
        .end_o    (mult_end_s)
    );

    float_add u_add (
        .aclk                 (clock_i),
        .s_axis_a_tvalid      (add_start_s),
        .s_axis_a_tdata       (acc_o),
        .s_axis_b_tvalid      (add_start_s),
        .s_axis_b_tdata       (prod_s),
        .m_axis_result_tvalid (sum_valid_s),
        .m_axis_result_tdata  (sum_s)
    );

    always_ff @(posedge clock_i, negedge resetb_i) begin
        if (!resetb_i) begin
            state_s <= IDLE;
            acc_o   <= 32'd0;
            end_o   <= 1'b0;
        end else begin
            case (state_s)
                IDLE: begin
                    if (clear_i) begin
                        acc_o <= 32'd0;
                    end
                    if (start_i) begin
                        end_o   <= 1'b0;
                        state_s <= MULT;
                    end
                end
                MULT: begin
                    if (mult_end_s) begin
                        state_s <= ADD;
                    end
                end
                ADD: begin
                    if (sum_valid_s) begin
                        acc_o   <= sum_s;
                        end_o   <= 1'b1;
                        state_s <= IDLE;
                    end
                end
                default: state_s <= IDLE;
            endcase
        end
    end

endmodule