#include <iostream>
#include <vector>
#include <string>
#include <cstring>
#include <cassert>
#include <stdio.h>
#include "obfESignSrv.h"

int main()
{
    zmq::context_t ctx;
    zmq::socket_t sock(ctx, zmq::socket_type::rep);
    sock.bind("tcp://*:5555");

    std::cout << "Sign Server listening on tcp://*:5555" << std::endl;

    while (1)
    {
        zmq::message_t req_msg;
        clsag_sign_req sign_req;

        sock.recv(req_msg, zmq::recv_flags::none);
        std::cout << "Received message of size: " << req_msg.size() << " bytes" << std::endl;
        // print_hex_dump(req_msg.to_string(), "[IN]");

        serialization::parse_binary(req_msg.to_string(), sign_req);
        // clsag sig = sign_then_enc_then_dec_CLSAG_Gen(sign_req);
        clsag sig = esign_then_dec_CLSAG_Gen(sign_req);

        string blob;
        serialization::dump_binary(sig, blob);
        std::cout << "Sending response of size: " << blob.size() << " bytes" << std::endl;
        // print_hex_dump(blob, "[OUT]");
        zmq::message_t res_msg(blob.data(), blob.size());
        sock.send(res_msg, zmq::send_flags::none);
    }
    sock.close();
    return 0;
}
