//
//  #####  ###  ####  #####
//    #   #   # #   # #
//    #   ##### ####  ####
//    #   #   # #   #     #
//    #   #   # ####  ####
//
//  PocketOS - tab5 - copy benchmark
//

#pragma once
// Includes
#include <stdint.h>
// Only full native presents enter this policy. Transfer time is measured
// after staging/rotation; two warm-up samples per path are discarded.
class Tab5CopyBenchmark {
    unsigned seen_[2] = { 0, 0 }, count_[2] = { 0, 0 };
    uint64_t sum_[2] = { 0, 0 };
    bool next_ = false, done_ = false, selected_ = false;

public:

    bool use_dma() const { return done_ ? selected_ : next_; }

    bool done() const { return done_; }

    unsigned samples( bool dma ) const { return count_[dma ? 1 : 0]; }

    double mean( bool dma ) const {
        unsigned i = dma ? 1 : 0;
        return count_[i] ? double( sum_[i] ) / count_[i] : 0;
    }

    bool record( uint32_t us, bool actual_dma ) {
        if ( done_ ) return false;

        if ( next_ && !actual_dma ) {
            done_ = true;
            selected_ = false;
            return true;
        }

        unsigned i = next_ ? 1 : 0;

        if ( seen_[i]++ >= 2 ) {
            sum_[i] += us;
            ++count_[i];
        }

        if ( count_[0] == 8 && count_[1] == 8 ) {
            selected_ = sum_[1] < sum_[0];
            done_ = true;
            return true;
        }

        next_ = !next_;
        return false;
    }
};
