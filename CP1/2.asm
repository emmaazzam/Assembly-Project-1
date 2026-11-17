.data 
msgInput:.asciz "\nPlease enter input string: "
msgUpper:.asciz "\nNumber of upper case characters: "
msgLower:.asciz "\nNumber of lower case characters: "
msgDigits:.asciz "\nNumber of digits: "
InputString: .space 100	#Reserving room for 100 characters for input string

.text
.global main

main:
	
	call input		#Calling input function that will get user input string
	add s0, a0, zero 	#Putting base address of input string in s0 so doesnt get overwritten
	
	call uppercount		#Calling uppercount function that will count how many uppercase characters in inputstring
	add s1, a0, zero 	#Putting uppercount in s1 so doesnt get overwritten 	
	
	add a0, zero, s0	#Putting base address of input string in a0 to pass as parameter to function
	call lowercount		#Calling lowercount function that will count how many lowercase characters in inputstring
	add s2, a0, zero 	#Putting lowercount in s2 so doesnt get overwritten
	
	
	add a0, zero, s0  	#Putting base address of input string in a0 to pass as parameter to function
	call digitcount		#Calling digits function that will count how many digits in inputstring
	add s3, a0, zero 	#putting digitcount in s3 so doesnt get overwritten
	
	
	#Printing results
	la a0, msgUpper
	li a7, 4
	ecall
	add a0, zero, s1 	#s1 = upper
	li a7, 1
	ecall
	
	la a0, msgLower
	li a7, 4
	ecall
	add a0, zero, s2 	#s2 = lower
	li a7, 1
	ecall
	
	la a0, msgDigits
	li a7, 4
	ecall
	add a0, zero, s3 	#s3 = digits
	li a7, 1
	ecall

	#Program end
	exit: 
		li a7, 10
		ecall








input:
	la, a0, msgInput	#load message to be output into a0
	li a7, 4		#a7 = 4 to output string
	ecall			#system call to print the string that will prompt user to input a string
	
	la a0, InputString	#Where to put the base address of input string in memory 
	li a1, 100		#Max number of characters allowed = 100
	li a7, 8		#a7 = 8 to read string
	ecall
	
	#base address of input string already in a0 so no further instruction needed - return right away
	ret







uppercount:
	add t0, zero, zero 				#i = t0 = 0
	add t1, zero, zero				#uppercount = t1 = 0
	
	upperloop:
		add t3, a0, t0 				#t3 = address inputstring[i]
		lbu t3, 0(t3) 				#t3 =  inputstring[i]
		beq t3, zero, exitfunctionUpper 	#Exit loop if we've reached the end of the string
		
		
		addi t4, zero, 0x41			#hex for A
		bltu t3, t4, next_iterationUpper	#If inputstring[i] < 'A' then go to next iteration as inputstring[i] can't be capital letter
		addi t4, zero, 0x5A			#hex for Z
		bgtu t3, t4, next_iterationUpper	#If inputstring[i] > 'Z' then go to next iteration as inputstring[i] can't be capital letter
		
		addi t1, t1, 1				#If no branching occured then we have a captial letter. So increment uppercount
		
		next_iterationUpper: 
			addi t0, t0, 1 			#i++;
			j upperloop			#loop back
	
	exitfunctionUpper:
		add a0, zero, t1 			#put uppercount into a0 to return
		ret






lowercount:
	add t0, zero, zero 				#i = t0 = 0
	add t1, zero, zero 				#lowercount = t1 = 0
	
	lowerloop:
		add t3, a0, t0 				#t3 = address inputstring[i]
		lbu t3, 0(t3) 				#t3 =  inputstring[i]
		beq t3, zero, exitfunctionLower 	#Exit loop if we've reached the end of the string
		
		
		addi t4, zero, 0x61			#hex for a
		bltu t3, t4, next_iterationLower	#If inputstring[i] < 'a' then go to next iteration as inputstring[i] can't be lowercase letter
		addi t4, zero, 0x7A			#hex for z
		bgtu t3, t4, next_iterationLower	#If inputstring[i] > 'z' then go to next iteration as inputstring[i] can't be lowercase letter
		
		addi t1, t1, 1				#If no branching occured then we have a lowercase letter. So increment lowercount
		
		next_iterationLower: 
			addi t0, t0, 1 			#i++;
			j lowerloop			#loop back
	
	exitfunctionLower:
		add a0, zero, t1 			#put lowercount into a0 to return
		ret



digitcount:
	add t0, zero, zero 				#i = t0 = 0
	add t1, zero, zero 				#digitcount = t1 = 0
	
	digitloop:
		add t3, a0, t0 				#t3 = address inputstring[i]
		lbu t3, 0(t3) 				#t3 =  inputstring[i]
		beq t3, zero, exitfunctionDigits 	#Exit loop if we've reached the end of the string
		
		
		addi t4, zero, 0x30			#hex for 0
		bltu t3, t4, next_iterationDigits	#If inputstring[i] < '0' then go to next iteration as inputstring[i] can't be a digit
		addi t4, zero, 0x39			#hex for 9
		bgtu t3, t4, next_iterationDigits	#If inputstring[i] > '9' then go to next iteration as inputstring[i] can't be a digit
		
		addi t1, t1, 1				#If no branching occured then we have a digit. So increment digitcount
		
		next_iterationDigits: 
			addi t0, t0, 1 			#i++;
			j digitloop			#loop back
	
	exitfunctionDigits:
		add a0, zero, t1 			#put lowercount into a0 to return
		ret

