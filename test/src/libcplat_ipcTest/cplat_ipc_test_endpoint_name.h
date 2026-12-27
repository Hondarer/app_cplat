#ifndef CPLAT_IPC_TEST_ENDPOINT_NAME_H
#define CPLAT_IPC_TEST_ENDPOINT_NAME_H

#include <initializer_list>
#include <string>

// 宛先の名前 (Linux の抽象名、Windows のパイプの名前) の、要素の区切り文字。
// ipc_endpoint.c の CPLAT_IPC_INTERNAL_NAME_SEPARATOR と同じ値にする。
inline constexpr char kEndpointNameSeparator[] = "-";

// 要素を区切り文字でつなぎ、期待する宛先の名前を作る。
inline std::string join_endpoint_name(std::initializer_list<std::string> elements)
{
    std::string name;
    const char *separator = "";

    for (const std::string &element : elements)
    {
        name += separator;
        name += element;
        separator = kEndpointNameSeparator;
    }

    return name;
}

#endif /* CPLAT_IPC_TEST_ENDPOINT_NAME_H */
