#include <iostream>
#include "obfESignDecSrv.h"

int main()
{
    zmq::context_t ctx;
    zmq::socket_t sock(ctx, zmq::socket_type::rep);
    sock.bind("tcp://*:5556");

    std::cout << "Dec Server listening on tcp://*:5556" << std::endl;

    while (1)
    {
        zmq::message_t req_msg;
        clsag_sign_req sign_req;
        encd_clsag esig;

        sock.recv(req_msg, zmq::recv_flags::none);
        std::cout << "Received message of size: " << req_msg.size() << " bytes" << std::endl;
        // print_hex_dump(req_msg.to_string(), "[IN]");

        serialization::parse_binary(req_msg.to_string(), esig);
        clsag dsig;
        bool r = decryptCLSAG(esig, dsig, mkey.modulus, mkey.lambda);
        assert(r);

        string blob;
        serialization::dump_binary(dsig, blob);
        std::cout << "Sending response of size: " << blob.size() << " bytes" << std::endl;
        // print_hex_dump(blob, "[OUT]");
        zmq::message_t res_msg(blob.data(), blob.size());
        sock.send(res_msg, zmq::send_flags::none);
    }
    sock.close();
    return 0;
}
