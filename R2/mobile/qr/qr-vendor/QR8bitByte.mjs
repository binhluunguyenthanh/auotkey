import QRMode from './QRMode.mjs';

function QR8bitByte(data) {
	this.mode = QRMode.MODE_8BIT_BYTE;
	this.data = Array.from(new TextEncoder().encode(data));
}

QR8bitByte.prototype = {

	getLength : function() {
		return this.data.length;
	},
	
	write : function(buffer) {
		for (var i = 0; i < this.data.length; i++) {
			// not JIS ...
			buffer.put(this.data[i], 8);
		}
	}
};

export default QR8bitByte;
