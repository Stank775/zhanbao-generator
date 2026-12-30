#pragma once
#include <QString>
#include <exception>

// 全程序统一的用户可读错误（中文消息）。捕获后直接显示在状态栏/对话框中。
class ZbError : public std::exception
{
public:
    explicit ZbError(const QString& message) : m_msg(message) {}
    const QString& message() const { return m_msg; }
    const char* what() const noexcept override { return "zhanbao error"; }
private:
    QString m_msg;
};
