#ifndef GROUP_WRAPPER_HPP
#define GROUP_WRAPPER_HPP

#include <cstdint>
#include <stdexcept>
#include <cstring>
#include <string>

#include <gmp.h>


#include "csidh_upstream.hpp"

extern "C" {
    extern mpz_t cn;

    void init_classgroup(void);
    void clear_classgroup(void);
    void sample_from_classgroup(int8_t *vec);
    void sample_mod_cn(mpz_t a);
    void mod_cn_2_vec(mpz_t a, int8_t *vec);
}
    


class Curve {
public:
    Curve();
    explicit Curve(const public_key& pk);

    const public_key& raw() const;
    public_key& raw();

private:
    public_key pk_;
};

class GroupElement {
public:
    GroupElement();
    explicit GroupElement(const private_key& sk);

    static GroupElement sample();
    static GroupElement identity();

    GroupElement inverse() const;
    GroupElement compose(const GroupElement& other) const;

    const private_key& raw() const;
    void reduce();
    // Copy Constructor
    GroupElement(const GroupElement& other) {
        memcpy(&this->sk_, &other.sk_, sizeof(private_key));
    }
    private_key& raw();

private:
    private_key sk_;
};

class ScalarGroupElement {
public:
    ScalarGroupElement();
    explicit ScalarGroupElement(const std::string& decimal);

    static ScalarGroupElement sample();
    static ScalarGroupElement identity();
    static ScalarGroupElement from_vector(const GroupElement& g);

    ScalarGroupElement inverse() const;
    ScalarGroupElement compose(const ScalarGroupElement& other) const;
    GroupElement to_vector() const;

    const std::string& decimal() const;

private:
    std::string x_;
};

class CSIDHContext {
public:
    CSIDHContext();
    ~CSIDHContext();

    CSIDHContext(const CSIDHContext&) = delete;
    CSIDHContext& operator=(const CSIDHContext&) = delete;
};

Curve base_curve();
Curve act(const GroupElement& g, const Curve& E);
Curve act(const ScalarGroupElement& g, const Curve& E);

std::string class_group_order_decimal();
std::size_t class_group_scalar_num_bytes();

#endif
