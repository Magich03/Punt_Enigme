#!perl

package Item;

sub new
{
	my $class = shift;
	my $self = {
		_name => shift,
		_category => shift,
		_priceUSD => shift,
		_priceGBP => shift,
		_priceEUR => shift,
		_priceRUB => shift,
		_priceBRL => shift,
		_original_priceUSD => shift,
		_original_priceGBP => shift,
		_original_priceEUR => shift,
		_original_priceRUB => shift,
		_original_priceBRL => shift,
		_useCount => shift,
	};
#    print "Name is $self->{_name}\n";
#    print "Category is $self->{_category}\n";
#    print "Price is $self->{_price}\n";
	bless $self, $class;
	return $self;
}
sub DESTROY
{
#	print "Item::DESTROY called\n";
}
sub getName {
	my( $self ) = @_;
    return $self->{ _name };
}
sub getCategory {
	my( $self ) = @_;
    return $self->{ _category };
}
sub getPriceUSD {
	my( $self ) = @_;
    return $self->{ _priceUSD };
}
sub getPriceGBP {
	my( $self ) = @_;
    return $self->{ _priceGBP };
}
sub getPriceEUR {
	my( $self ) = @_;
    return $self->{ _priceEUR };
}
sub getPriceRUB {
	my( $self ) = @_;
    return $self->{ _priceRUB };
}
sub getPriceBRL {
	my( $self ) = @_;
    return $self->{ _priceBRL };
}
sub getOriginalPriceUSD {
	my( $self ) = @_;
    return $self->{ _original_priceUSD };
}
sub getOriginalPriceGBP {
	my( $self ) = @_;
    return $self->{ _original_priceGBP };
}
sub getOriginalPriceEUR {
	my( $self ) = @_;
    return $self->{ _original_priceEUR };
}
sub getOriginalPriceRUB {
	my( $self ) = @_;
    return $self->{ _original_priceRUB };
}
sub getOriginalPriceBRL {
	my( $self ) = @_;
    return $self->{ _original_priceBRL };
}
sub getUseCount {
	my( $self ) = @_;
    return $self->{ _useCount };
};
sub isHat {
	my( $self ) = @_;
	my $cat = $self->{ _category };
	if ( $cat eq "Hat" or $cat eq "New Hat" or $cat eq "Unique Hat" )
	{
		return 1;
	}
	return 0;
}
sub isWeapon {
	my( $self ) = @_;
	my $cat = $self->{ _category };
	if ( $cat eq "Weapon" or $cat eq "New Weapon" or $cat eq "Unique Weapon" )
	{
		return 1;
	}
	return 0;
}
sub isTool {
	my( $self ) = @_;
	my $cat = $self->{ _category };
	if ( $cat eq "Tool" )
	{
		return 1;
	}
	return 0;
}
1;
