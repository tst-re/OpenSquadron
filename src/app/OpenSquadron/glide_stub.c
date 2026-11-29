/**
 * @file glide_stub.c
 * @brief Stand-in for the deferred Glide renderer backend.
 *
 * The Glide backend (src/libs/engine/hal/glide) is not part of the build; it needs
 * the 3dfx SDK and is deferred. The frame loops still call this tiny
 * "renderer ready" predicate once per frame, which in the original program
 * always returns 1.
 */

char glide_sub_573D40(void);

char glide_sub_573D40(void)
{
    return 1;
}
