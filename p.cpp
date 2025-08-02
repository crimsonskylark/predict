#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <unordered_map>

#define STATE_TO_STR( State ) BhrStateToString( State ).c_str( )

template < uint8_t BitCount > struct SaturatingCounter {
  static_assert( BitCount <= 64, "BitCount too large" );

  enum ConfidenceLevel { StrongNotTaken, WeakNotTaken, WeakTaken, StrongTaken };

  constexpr auto MaxValue( ) const { return ( 1llu << BitCount ) - 1llu; }

  SaturatingCounter( ) {
    Value_ = WeakTaken; /* Confidence starts unbiased (?) in the middle. */
  }

  void Increment( ) {
    if ( Value_ < MaxValue( ) ) {
      Value_++;
    }
  }

  void Decrement( ) {
    if ( Value_ > 0 ) {
      Value_--;
    }
  }

  void Reset( ) { Value_ = WeakTaken; }

  std::string AsString( ) const {
    switch ( Value_ ) {
    case StrongNotTaken:
      return "StrongNotTaken";
    case WeakNotTaken:
      return "WeakNotTaken";
    case WeakTaken:
      return "WeakTaken";
    case StrongTaken:
      return "StrongTaken";
    }
  }

  constexpr uint8_t Value( ) const { return Value_; }

private:
  uint8_t Value_{ };
};

enum class BHR_STATE : uint8_t {
  NT_NT = 0b00, // [oldest, newest]
  NT_T = 0b01,
  T_NT = 0b10,
  T_T = 0b11
};

static std::string BhrStateToString( BHR_STATE State ) {
  switch ( State ) {
  case BHR_STATE::NT_NT:
    return "NotTakenNotTaken";
  case BHR_STATE::NT_T:
    return "NotTakenTaken";
  case BHR_STATE::T_NT:
    return "TakenNotTaken";
  case BHR_STATE::T_T:
    return "TakenTaken";
  }
}

using BranchHistoryTable = std::unordered_map< BHR_STATE, SaturatingCounter< 2 > >;

struct BranchHistoryRegister {
  BHR_STATE          State{ BHR_STATE::NT_NT };
  BranchHistoryTable Bht{
      {BHR_STATE::NT_NT, SaturatingCounter< 2 >( )},
      { BHR_STATE::NT_T, SaturatingCounter< 2 >( )},
      { BHR_STATE::T_NT, SaturatingCounter< 2 >( )},
      {  BHR_STATE::T_T, SaturatingCounter< 2 >( )},
  };

  void Dump( ) {
    std::printf( "[ ! ] Verdict:\n" );
    for ( auto &[ K, V ] : Bht ) {
      std::cout << "[ ! ] " << BhrStateToString( K ) << ": " << V.Value( ) << " ("
                << ( ( V.Value( ) >= 2 ) ? "T" : "NT" ) << ")\n";
    }
  }

  bool Predict( ) const { return ( Bht.at( State ).Value( ) >> 1 ) & 1; }

  void Update( bool Taken ) {
    auto &Counter = Bht.at( State );
    if ( Taken ) {
      Counter.Increment( );
      std::printf(
          "[ + ] Branch taken. Updated confidence for '%s' (%u) to %s\n",
          STATE_TO_STR( State ),
          State,
          Counter.AsString( ).c_str( )
      );
    } else {
      Counter.Decrement( );
      std::printf(
          "[ + ] Branch not taken. Updated confidence for '%s' (%u) to "
          "%s\n",
          STATE_TO_STR( State ),
          State,
          Counter.AsString( ).c_str( )
      );
    }

    Shift( Taken );
  }

  void Reset( ) {
    State = BHR_STATE::T_NT;
    Bht.at( BHR_STATE::NT_NT ).Reset( );
    Bht.at( BHR_STATE::NT_T ).Reset( );
    Bht.at( BHR_STATE::T_NT ).Reset( );
    Bht.at( BHR_STATE::T_T ).Reset( );
  }

private:
  void Shift( bool Taken ) {
    State = ( BHR_STATE )( ( ( ( uint8_t )State << 1u ) + ( uint8_t )Taken ) & 0b11 );
    std::printf(
        "[ + ] Branch was '%s', shifting state to '%s'\n",
        Taken ? "Taken" : "Not taken",
        STATE_TO_STR( State )
    );
  }
};

#define REPREDICT( ) Prediction = Bhr.Predict( )

/* T NT T NT */
static void TestAlternatingBranches( BranchHistoryRegister &Bhr ) {
  std::printf( "----------------------------------------------------\n" );
  std::printf( "Starting %s\n", __FUNCTION__ );

  /* BHR is initialized to "Taken, not taken", so it will predict "Taken" upon first call.
   */
  auto Prediction = Bhr.Predict( );

  _ASSERTE( Prediction == true );
  Bhr.Update( true );
  _ASSERTE( Bhr.State == BHR_STATE::NT_T );

  /* Predict taken again, but this time it is not taken. */
  REPREDICT( );
  _ASSERTE( Prediction == true );
  Bhr.Update( false );
  _ASSERTE( Bhr.State == BHR_STATE::T_NT );

  REPREDICT( );
  _ASSERTE( Prediction == true );
  Bhr.Update( true );
  _ASSERTE( Bhr.State == BHR_STATE::NT_T );

  REPREDICT( );
  _ASSERTE( Prediction == false );
  Bhr.Update( false );
  _ASSERTE( Bhr.State == BHR_STATE::T_NT );
}

/* T T T */
static void TestAllTaken( BranchHistoryRegister &Bhr ) {
  std::printf( "----------------------------------------------------\n" );
  std::printf( "Starting %s\n", __FUNCTION__ );

  auto Prediction = Bhr.Predict( );

  _ASSERTE( Prediction == true );
  Bhr.Update( true );
  _ASSERTE( Bhr.State == BHR_STATE::NT_T );

  REPREDICT( );
  _ASSERTE( Prediction == true );
  Bhr.Update( true );
  _ASSERTE( Bhr.State == BHR_STATE::T_T );

  REPREDICT( );
  _ASSERTE( Prediction == true );
  Bhr.Update( true );
  _ASSERTE( Bhr.State == BHR_STATE::T_T );
}

/* NT NT NT */
static void TestAllNotTaken( BranchHistoryRegister &Bhr ) {
  std::printf( "----------------------------------------------------\n" );
  std::printf( "Starting %s\n", __FUNCTION__ );

  auto Prediction = Bhr.Predict( );

  _ASSERTE( Prediction == true );
  Bhr.Update( false );
  _ASSERTE( Bhr.State == BHR_STATE::NT_NT );

  REPREDICT( );
  Bhr.Update( false );
  _ASSERTE( Bhr.State == BHR_STATE::NT_NT );

  REPREDICT( );
  Bhr.Update( false );
  _ASSERTE( Bhr.State == BHR_STATE::NT_NT );
}

int main( ) {
  BranchHistoryRegister Bhr{ };

  TestAlternatingBranches( Bhr );
  Bhr.Dump( );
  Bhr.Reset( );

  TestAllTaken( Bhr );

  Bhr.Dump( );
  Bhr.Reset( );

  TestAllNotTaken( Bhr );

  Bhr.Dump( );
  Bhr.Reset( );
}
