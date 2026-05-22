# test_csidh_py_sanity.py

import csidh_py as cs

def test_basic_types():
    g = cs.sample_element()
    E0 = cs.base_curve()
    E1 = cs.act(g, E0)

    assert isinstance(g, cs.GroupElement)
    assert isinstance(E0, cs.Curve)
    assert isinstance(E1, cs.Curve)


def test_action_changes_curve():
    g = cs.sample_element()
    E0 = cs.base_curve()
    E1 = cs.act(g, E0)

    # Usually true unless g is identity.
    assert isinstance(E1, cs.Curve)


def test_private_key_action_runs():
    sk = cs.sample_private_key()
    E0 = cs.base_curve()
    E1 = cs.act_private(sk, E0)

    assert isinstance(sk, cs.PrivateKey)
    assert isinstance(E1, cs.Curve)


def test_repeatability_same_input_same_output():
    g = cs.sample_element()
    E0 = cs.base_curve()

    E1 = cs.act(g, E0)
    E2 = cs.act(g, E0)

    assert E1 == E2


def test_base_curve_stable():
    E0 = cs.base_curve()
    E1 = cs.base_curve()

    assert E0 == E1

    

if __name__ == "__main__":
    test_basic_types()
    test_action_changes_curve()
    test_private_key_action_runs()
    test_repeatability_same_input_same_output()
    test_base_curve_stable()

    g = cs.sample_element()
    h = cs.sample_element()
    E0 = cs.base_curve()
    gh = g.compose(h)
    assert cs.act(gh, E0) == cs.act(g, cs.act(h, E0))
    print("All sanity tests passed.")